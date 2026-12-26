#include <apps/openmw/mwrender/scenelight.hpp>
#include <games/oblivion/rules/creaturecollision.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/scene/attachments.hpp>
#include <games/oblivion/scene/heldarrow.hpp>
#include "rules.hpp"
#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/vismask.hpp>
#include "oblivionnpcanimation.hpp"

#include <apps/openmw/mwmechanics/character.hpp>
#include "tes4hair.hpp"
#include <games/oblivion/scene/oblivionattachment.hpp>
#include "oblivioneffectshader.hpp"
#include <games/oblivion/world/oblivionvisualability.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <unordered_map>

#include <osg/Group>
#include <osg/Image>
#include <osg/Material>
#include <osg/StateSet>
#include <osg/Texture2D>
#include <components/esm4/loadarma.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadeyes.hpp>
#include <components/esm4/loadhair.hpp>
#include <components/esm4/loadhdpt.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <games/oblivion/rules/facegen.hpp>
#include <games/oblivion/rules/bipedmodel.hpp>

#include <components/misc/resourcehelpers.hpp>
#include <components/misc/osguservalues.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/nifosg/matrixtransform.hpp>
#include <components/nif/node.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/imagemanager.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/nifbullet/actorragdoll.hpp>
#include <components/sceneutil/attach.hpp>
#include <components/sceneutil/lightcommon.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/riggeometry.hpp>
#include <components/sceneutil/skeleton.hpp>
#include <components/vfs/manager.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <games/oblivion/classes/oblivionnpc.hpp>
#include <apps/openmw/mwmechanics/weapontype.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <apps/openmw/mwrender/util.hpp>

namespace MWRender
{
    template <class Record>
    static std::string_view chooseTes4EquipmentModel(const Record* rec, bool isFemale)
    {
        return ESM4::bipedModelForSex(rec->mModelMale, rec->mModelFemale, isFemale).getOriginal();
    }

    static const osg::Node* findTes4HeadBindNode(const osg::Node& node)
    {
        if (Misc::StringUtils::ciEqual(node.getName(), "Bip01 Head"))
            return &node;
        if (const osg::Group* group = node.asGroup())
            for (unsigned i = 0; i < group->getNumChildren(); ++i)
                if (const osg::Node* head = findTes4HeadBindNode(*group->getChild(i)))
                    return head;
        return nullptr;
    }

    ESM4EquipmentAnimation::ESM4EquipmentAnimation(const MWWorld::Ptr& ptr,
        osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem)
        : Animation(ptr, std::move(parentNode), resourceSystem)
    {
    }

    void ESM4EquipmentAnimation::equipmentChanged()
    {
        // Native prepared unequip/drop notifications own inventory changes.
        // Refresh worn parts as well as the independently tracked weapon.
        refreshEquipment();
    }

    void ESM4EquipmentAnimation::refreshEquipment()
    {
        updateWeapon();
    }

    OblivionNpcAnimation::OblivionNpcAnimation(
        const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem)
        : ESM4EquipmentAnimation(ptr, std::move(parentNode), resourceSystem)
    {
        const std::string skeleton = mPtr.getClass().getCorrectedModel(mPtr);
        setObjectRoot(skeleton, true, true, false);
        // A saved XRGD pose is already the final animation state of a corpse.
        // Do not let the generic non-actor controller start an idle KF whose
        // update callbacks would overwrite that pose during scene traversal.
        if (mPtr.getCellRef().getRagdollPose() == nullptr)
            addAnimDirectory(VFS::Path::Normalized(skeleton).parent());
        updateParts();
        refreshAnimationBindings();
        const std::size_t ragdollBones = applyRagdollPose();
        const ESM4::Race* race = MWClass::OblivionNpc::getRace(mPtr);
        Log(Debug::Info) << "M11 actor assembled: ref=" << mPtr.getCellRef().getRefId() << " race="
                         << (race ? race->mEditorId : std::string("<missing>")) << " sex="
                         << (MWClass::OblivionNpc::isFemale(mPtr) ? "female" : "male") << " parts=" << mParts.size()
                         << " face_morph_meshes=" << mFaceMorphs.size()
                         << " animation_groups=" << mSupportedAnimations.size() << " ragdoll_bones=" << ragdollBones;
    }

    void OblivionNpcAnimation::updateParts()
    {
        if (mObjectRoot == nullptr)
            return;
        const ESM4::Npc* traits = MWClass::OblivionNpc::getTraitsRecord(mPtr);
        if (traits == nullptr)
            return;
        if (traits->mIsTES4)
        {
            const auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
            auto visual = world ? MWWorld::Game::getActorVisualAbility(*world, mPtr.getCellRef().getFormKey()) : std::nullopt;
            if (!visual)
            {
                const auto& store = *MWBase::Environment::get().getESMStore();
                if (const auto* rules = store.visualAbilityRules())
                    visual = rules->mNpc(store, *mPtr.get<ESM4::Npc>()->mBase);
            }
            const auto* shader = visual ? visual->mShader : nullptr;
            if (shader != mVisualAbilityShader)
            {
                if (mVisualAbility)
                    mVisualAbility->refreshSurface(*mObjectRoot);
                mVisualAbilityShader = shader;
                mVisualAbility = visual
                    ? createOblivionActorShader(*visual->mShader, visual->mActorAlpha, *mResourceSystem)
                    : nullptr;
            }
            updatePartsTES4(*traits);
            if (mVisualAbility)
            {
                mVisualAbility->refreshSurface(*mObjectRoot);
                for (const auto& part : mParts)
                    mVisualAbility->attach(*part->getNode());
            }
        }
        else if (traits->mIsFONV)
        {
            // Not implemented yet
        }
        else
        {
            // There is no easy way to distinguish TES5 and FO3.
            // In case of FO3 the function shouldn't crash the game and will
            // only lead to the NPC not being rendered.
            updatePartsTES5(*traits);
        }
    }

    void OblivionNpcAnimation::refreshEquipment()
    {
        mExtraLightSource = nullptr;
        mShieldBindingIdentity.reset();
        mCarriedShieldStorageIdentity.reset();
        mCarriedShield = {};
        mCarriedShieldNode = nullptr;
        mShieldDropAnchor = nullptr;
        mCarriedShieldModel = VFS::Path::Normalized();
        mCarriedShieldRecordModel.clear();
        mCarriedShieldSourceHash.clear();
        mParts.clear();
        mNodeMap.clear();
        mNodeMapCreated = false;
        mFaceMorphs.clear();
        updateParts();
        updateWeapon();
    }

    void ESM4EquipmentAnimation::showWeapons(bool showWeapon)
    {
        mShowWeapon = showWeapon;
        updateWeapon();
    }

    void ESM4EquipmentAnimation::attachArrow()
    {
        Oblivion::attachHeldArrow(*this);
    }

    void ESM4EquipmentAnimation::detachArrow()
    {
        clearHeldProjectile();
    }

    void ESM4EquipmentAnimation::updateWeapon()
    {
        clearHeldProjectile();
        mWeaponBindingIdentity.reset();
        mCarriedWeapon = MWWorld::ConstPtr();
        mCarriedWeaponModel = VFS::Path::Normalized();
        mCarriedWeaponRecordModel.clear();
        mCarriedWeaponSourceHash.clear();
        mWeaponParts.clear();
        mNodeMap.clear();
        mNodeMapCreated = false;
        updateWeaponParts();
        refreshAnimationBindings();
    }

    void ESM4EquipmentAnimation::updateWeaponParts()
    {
        if (!mShowWeapon || mObjectRoot == nullptr) return;
        if (mPtr.getType() == ESM::REC_CREA4)
        {
            if (!(mPtr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_WeapAndShield))
                return;
        }
        else
        {
            const ESM4::Npc* traits = MWClass::OblivionNpc::getTraitsRecord(mPtr);
            if (!traits || !traits->mIsTES4) return;
        }

        // Read the same live item instance used by the contact dispatcher.
        // Selecting a second item from the saved native inventory would hide
        // equipment publication bugs by drawing a different weapon.
        const MWWorld::InventoryStore& inventory = mPtr.getClass().getInventoryStore(mPtr);
        const auto weapon = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        if (weapon == inventory.end())
            return;
        // insertPart accepts a record-relative model and resolves meshes/.
        // Passing getCorrectedModel here would prepend that directory twice.
        const std::string model(weapon->getClass().getModel(*weapon).value());
        if (model.empty())
            return;
        const auto path = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model));
        if (!mResourceSystem->getVFS()->exists(path))
        {
            Log(Debug::Warning) << "Unable to attach ESM4 carried weapon " << path << ": mesh is missing";
            return;
        }
        if (osg::ref_ptr<osg::Node> attached
            = insertPart(model, "Weapon", {}, false, &mWeaponParts, &mCarriedWeaponSourceHash))
        {
            hideOblivionWeaponScabbard(*attached);
            mCarriedWeapon = *weapon;
            mCarriedWeaponModel = path;
            mCarriedWeaponRecordModel = model;
            mWeaponBindingIdentity = std::make_shared<const char>(0);
            Log(Debug::Info) << "M15 carried weapon attached: ref=" << mPtr.getCellRef().getRefId()
                             << " item=" << weapon->getCellRef().getRefId() << " model=" << model
                             << " bone=Weapon";
        }
    }

    std::optional<ESM4EquipmentAnimation::CarriedWeaponPose> ESM4EquipmentAnimation::captureCarriedWeaponPose(
        const MWWorld::ConstPtr& item) const
    {
        if (!mShowWeapon || !mWeaponBindingIdentity || mCarriedWeaponSourceHash.size() != 16
            || item.isEmpty() || item != mCarriedWeapon
            || mWeaponParts.size() != 1)
            return std::nullopt;
        const MWWorld::InventoryStore& inventory = mPtr.getClass().getInventoryStore(mPtr);
        const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        if (equipped == inventory.end() || *equipped != item || item.getCellRef().getCount() != 1)
            return std::nullopt;
        auto* placement = mPtr.getRefData().getBaseNode();
        if (!placement)
            return std::nullopt;
        auto scene = OblivionAttachedWeaponPose::capture(*placement, *mWeaponParts.front()->getNode());
        if (!scene)
            return std::nullopt;
        CarriedWeaponPose result{ item, mCarriedWeaponModel, mCarriedWeaponSourceHash,
            std::move(*scene), mWeaponBindingIdentity };
        if (!isCurrentCarriedWeaponPose(result))
            return std::nullopt;
        return result;
    }

    bool ESM4EquipmentAnimation::isCurrentCarriedWeaponPose(const CarriedWeaponPose& pose) const noexcept
    {
        try
        {
            const auto identity = pose.mBindingIdentity.lock();
            if (!identity || identity != mWeaponBindingIdentity || !mShowWeapon
                || pose.mItem.isEmpty() || pose.mItem != mCarriedWeapon
                || pose.mModel != mCarriedWeaponModel
                || pose.mSourceHash.size() != 16 || pose.mSourceHash != mCarriedWeaponSourceHash
                || mWeaponParts.size() != 1
                || pose.mScene.getAttachedNode() != mWeaponParts.front()->getNode().get()
                || pose.mScene.getPlacementNode() != mPtr.getRefData().getBaseNode())
                return false;
            const MWWorld::InventoryStore& inventory = mPtr.getClass().getInventoryStore(mPtr);
            const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            return equipped != inventory.end() && *equipped == pose.mItem
                && pose.mItem.getCellRef().getCount() == 1
                // Keep path allocation/normalization in preparation. Classes
                // expose a borrowed normalized record path for revalidation.
                && pose.mItem.getClass().getModel(pose.mItem).value() == mCarriedWeaponRecordModel
                && pose.mScene.matchesCurrentScene();
        }
        catch (...)
        {
            return false;
        }
    }

    std::optional<ESM4EquipmentAnimation::CarriedShieldPose> ESM4EquipmentAnimation::captureCarriedShieldPose(
        const MWWorld::ConstPtr& item) const
    {
        if (!mShieldBindingIdentity || mCarriedShieldStorageIdentity.expired() || item.isEmpty() || item != mCarriedShield
            || !mCarriedShieldNode || !mShieldDropAnchor || mCarriedShieldSourceHash.size() != 16)
            return std::nullopt;
        auto* placement = mPtr.getRefData().getBaseNode();
        if (!placement) return std::nullopt;
        auto attached = OblivionAttachedWeaponPose::capture(*placement, *mCarriedShieldNode);
        auto anchor = OblivionAttachedWeaponPose::capture(*placement, *mShieldDropAnchor);
        if (!attached || !anchor) return std::nullopt;
        CarriedShieldPose result{{item, mCarriedShieldModel, mCarriedShieldSourceHash,
            std::move(*attached), mShieldBindingIdentity}, std::move(*anchor)};
        if (!isCurrentCarriedShieldPose(result)) return std::nullopt;
        return result;
    }

    bool ESM4EquipmentAnimation::isCurrentCarriedShieldPose(const CarriedShieldPose& pose) const noexcept
    {
        try
        {
            const auto& attached = pose.mAttachment;
            const auto identity = attached.mBindingIdentity.lock();
            if (!identity || identity != mShieldBindingIdentity || mCarriedShieldStorageIdentity.expired()
                || attached.mItem.isEmpty()
                || attached.mItem != mCarriedShield || attached.mModel != mCarriedShieldModel
                || attached.mSourceHash.size() != 16 || attached.mSourceHash != mCarriedShieldSourceHash
                || attached.mScene.getAttachedNode() != mCarriedShieldNode.get()
                || attached.mScene.getPlacementNode() != mPtr.getRefData().getBaseNode()
                || pose.mDropAnchor.getAttachedNode() != mShieldDropAnchor.get()
                || !mShieldDropAnchor || std::string_view(mShieldDropAnchor->getName()).substr(
                    0, mShieldDropAnchor->getName().find('\0')) != "Bip01 L ForearmTwist"
                || pose.mDropAnchor.getPlacementNode() != attached.mScene.getPlacementNode())
                return false;
            const MWWorld::InventoryStore& inventory = mPtr.getClass().getInventoryStore(mPtr);
            const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
            if (equipped == inventory.end() || *equipped != attached.mItem
                || equipped->getType() != ESM::REC_ARMO || equipped->getCellRef().getCount() != 1
                || equipped->get<ESM::Armor>()->mBase->mData.mType != ESM::Armor::Shield)
                return false;
            const auto refId = equipped->getCellRef().getRefId();
            const auto* id = refId.getIf<ESM::FormId>();
            if (!id) return false;
            const auto* armor = MWBase::Environment::get().getESMStore()->get<ESM4::Armor>().search(*id);
            return armor && (armor->mArmorFlags & ESM4::Armor::TES4_Shield)
                && chooseTes4EquipmentModel(armor, MWClass::OblivionNpc::isFemale(mPtr)) == mCarriedShieldRecordModel
                && attached.mScene.matchesCurrentScene() && pose.mDropAnchor.matchesCurrentScene();
        }
        catch (...) { return false; }
    }

    std::optional<ESM4EquipmentAnimation::CarriedWeaponBody> ESM4EquipmentAnimation::captureCarriedWeaponBody(
        const MWWorld::ConstPtr& item) const
    {
        auto pose = captureCarriedWeaponPose(item);
        if (!pose || !pose->mModel.value().ends_with(".nif"))
            return std::nullopt;
        const auto file = mResourceSystem->getNifFileManager()->get(pose->mModel);
        if (file->mPath != pose->mModel || file->mHash != pose->mSourceHash)
            return std::nullopt;
        auto definition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
            NifBullet::loadActorRagdollDefinition(*file));
        if (definition->mBodies.empty())
            return std::nullopt;
        CarriedWeaponBody result{std::move(*pose), std::move(definition)};
        if (!isCurrentCarriedWeaponBody(result))
            return std::nullopt;
        return result;
    }

    bool ESM4EquipmentAnimation::isCurrentCarriedWeaponBody(const CarriedWeaponBody& body) const noexcept
    {
        return body.mDefinition && body.mDefinition->mSourceHash == body.mPose.mSourceHash
            && isCurrentCarriedWeaponPose(body.mPose);
    }

    std::optional<ESM4EquipmentAnimation::CarriedWeaponDrop> ESM4EquipmentAnimation::captureCarriedWeaponDrop(
        const MWWorld::ConstPtr& item, const Nif::NiTransform& placement) const
    {
        auto body = captureCarriedWeaponBody(item);
        if (!body) return std::nullopt;
        const auto& nodes = getNodeMap();
        const auto anchor = nodes.find("weapon");
        if (anchor == nodes.end()) return std::nullopt;
        auto scene = OblivionAttachedWeaponPose::capture(
            *mPtr.getRefData().getBaseNode(), *anchor->second);
        if (!scene) return std::nullopt;
        auto native = OblivionDroppedWeaponPose::capture(*scene, placement);
        if (!native) return std::nullopt;
        const auto file = mResourceSystem->getNifFileManager()->get(body->mPose.mModel);
        if (file->mPath != body->mPose.mModel || file->mHash != body->mPose.mSourceHash)
            return std::nullopt;
        auto referenceDefinition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
            NifBullet::loadWeaponReferenceRagdollDefinition(*file));
        CarriedWeaponDrop result{std::move(*body), std::move(*native), std::move(referenceDefinition)};
        if (!isCurrentCarriedWeaponDrop(result, placement)) return std::nullopt;
        return result;
    }

    bool ESM4EquipmentAnimation::isCurrentCarriedWeaponDrop(
        const CarriedWeaponDrop& drop, const Nif::NiTransform& placement) const noexcept
    {
        if (!isCurrentCarriedWeaponBody(drop.mBody) || !mNodeMapCreated
            || !drop.mReferenceDefinition || !drop.mReferenceDefinition->mReferenceRoot
            || drop.mReferenceDefinition->mSourceHash != drop.mBody.mPose.mSourceHash) return false;
        // getNodeMap() can allocate/build through scene traversal. Preparation
        // populates the map; callback-free validation only borrows it.
        const auto anchor = mNodeMap.find("weapon");
        return anchor != mNodeMap.end() && anchor->second.get() == drop.mAnchor.getAnchor()
            && drop.mAnchor.getPlacementNode() == drop.mBody.mPose.mScene.getPlacementNode()
            && drop.mAnchor.matchesCurrentScene(placement);
    }

    std::optional<ESM4EquipmentAnimation::CarriedWeaponDrop> ESM4EquipmentAnimation::captureCarriedWeaponDrop(
        const MWWorld::ConstPtr& item, const MWWorld::ESMStore& store) const
    {
        const auto placement = resolveOblivionActorDropPlacement(mPtr, store);
        return placement ? captureCarriedWeaponDrop(item, *placement) : std::nullopt;
    }

    bool ESM4EquipmentAnimation::isCurrentCarriedWeaponDrop(
        const CarriedWeaponDrop& drop, const MWWorld::ESMStore& store) const noexcept
    {
        if (!isCurrentCarriedWeaponBody(drop.mBody)) return false;
        const auto placement = resolveOblivionActorDropPlacement(mPtr, store);
        return placement && isCurrentCarriedWeaponDrop(drop, *placement);
    }

    osg::ref_ptr<osg::Node> ESM4EquipmentAnimation::insertPart(
        std::string_view model, std::string_view attachBone, std::string_view texture,
        bool correctHeadPartOrientation, std::vector<PartHolderPtr>* parts, std::string* sourceHash)
    {
        if (model.empty())
            return {};

        Resource::SceneManager* sceneManager = mResourceSystem->getSceneManager();
        const VFS::Path::Normalized path
            = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model));
        try
        {
            osg::ref_ptr<const osg::Node> node = sceneManager->getTemplate(path);
            std::string hash;
            if (sourceHash)
                node->getUserValue(Misc::OsgUserValues::sFileHash, hash);
            osg::Group* attachment = mObjectRoot.get();
            osg::Quat attachmentAttitude;
            const osg::Quat* attitude = nullptr;
            if (dynamic_cast<const SceneUtil::Skeleton*>(node.get()) == nullptr && !attachBone.empty())
            {
                const NodeMap& nodes = getNodeMap();
                const auto found = nodes.find(Misc::StringUtils::lowerCase(attachBone));
                if (found == nodes.end() || found->second->asGroup() == nullptr)
                {
                    Log(Debug::Warning) << "Unable to attach ESM4 actor part " << path << ": bone '" << attachBone
                                        << "' is missing";
                    return {};
                }
                attachment = found->second->asGroup();
                if (correctHeadPartOrientation && Misc::StringUtils::ciEqual(attachBone, "Bip01 Head"))
                {
                    // A live head may already be animated or ragdolled when
                    // equipment is refreshed. FaceGen's axis correction comes
                    // from the immutable authored skeleton, not that pose.
                    const auto skeleton = sceneManager->getTemplate(
                        VFS::Path::Normalized(mPtr.getClass().getCorrectedModel(mPtr)));
                    if (const osg::Node* head = findTes4HeadBindNode(*skeleton))
                    {
                        const osg::MatrixList matrices = head->getWorldMatrices(skeleton.get());
                        if (!matrices.empty())
                        {
                            attachmentAttitude = getTes4HeadPartCorrection(matrices.front());
                            attitude = &attachmentAttitude;
                        }
                    }
                }
            }

            osg::ref_ptr<osg::Node> attached
                = SceneUtil::attach(std::move(node), mObjectRoot, {}, attachment, sceneManager, attitude);
            // This independently loaded part follows the actor's rig through
            // its ordinary renderer callbacks; it is not another physical rig.
            attached->setUserValue("openmwNativeActorAttachment", true);
            isolateTes4ActorGeometry(*attached);
            if (!texture.empty())
            {
                const std::size_t overridden
                    = overrideAllTextures(VFS::Path::Normalized(texture), mResourceSystem, *attached);
                if (overridden == 0)
                    Log(Debug::Warning) << "Unable to override ESM4 actor part texture " << texture
                                        << " on " << path;
            }
            auto& destination = parts ? *parts : mParts;
            destination.emplace_back(std::make_unique<PartHolder>(std::move(attached)));
            if (sourceHash)
                *sourceHash = std::move(hash);
            return destination.back()->getNode();
        }
        catch (const std::exception& e)
        {
            Log(Debug::Warning) << "Unable to attach ESM4 actor part " << path << ": " << e.what();
            return {};
        }
    }

    namespace
    {
        float faceCoefficient(
            const std::vector<float>& raceValues, const std::vector<float>& npcValues, std::size_t index)
        {
            const float race = index < raceValues.size() ? raceValues[index] : 0.f;
            const float npc = index < npcValues.size() ? npcValues[index] : 0.f;
            return race + npc;
        }

        std::string_view defaultTes4BodyMesh(std::size_t part, bool female)
        {
            switch (part)
            {
                case ESM4::Race::UpperBody:
                    return female ? "characters/_male/femaleupperbody.nif" : "characters/_male/upperbody.nif";
                case ESM4::Race::LowerBody:
                    return female ? "characters/_male/femalelowerbody.nif" : "characters/_male/lowerbody.nif";
                case ESM4::Race::Hands:
                    return "characters/_male/hand.nif";
                case ESM4::Race::Feet:
                    return "characters/_male/foot.nif";
                default:
                    return {};
            }
        }

        osg::ref_ptr<osg::Vec3Array> cloneVertices(const osg::Geometry& geometry)
        {
            const auto* source = dynamic_cast<const osg::Vec3Array*>(geometry.getVertexArray());
            if (source == nullptr)
                return {};
            return static_cast<osg::Vec3Array*>(source->clone(osg::CopyOp::DEEP_COPY_ALL));
        }

        struct GeometryVisitor : osg::NodeVisitor
        {
            GeometryVisitor()
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
            {
            }

            void apply(osg::Drawable& drawable) override
            {
                if (auto* rig = dynamic_cast<SceneUtil::RigGeometry*>(&drawable))
                    mRigs.emplace_back(rig);
                else if (auto* geometry = dynamic_cast<osg::Geometry*>(&drawable))
                    mGeometry.emplace_back(geometry);
                traverse(drawable);
            }

            std::vector<osg::observer_ptr<osg::Geometry>> mGeometry;
            std::vector<osg::observer_ptr<SceneUtil::RigGeometry>> mRigs;
        };

        void suppressFacePartExportLights(osg::StateSet& state)
        {
            // Legacy ear and hair NIFs include the modeller's default lights.
            for (const auto* name : { "nifEmbeddedLightAmbient", "nifEmbeddedLightDirection" })
                state.addUniform(new osg::Uniform(name, osg::Vec4f()),
                    osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);
        }

        struct FaceMaterialVisitor : osg::NodeVisitor
        {
            explicit FaceMaterialVisitor(bool eye)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                , mEye(eye)
            {
                setNodeMaskOverride(~0u);
            }

            void apply(osg::Node& node) override
            {
                const osg::StateSet* state = node.getStateSet();
                const auto* attribute = state ? state->getAttributePair(osg::StateAttribute::MATERIAL) : nullptr;
                if (attribute)
                {
                    const auto& source = static_cast<const osg::Material&>(*attribute->first);
                    osg::ref_ptr<osg::Material> material = new osg::Material(source);
                    if (mEye)
                    {
                        // The exported white, low-gloss material washes out the iris near point lights.
                        const auto& specular = source.getSpecular(osg::Material::FRONT);
                        material->setSpecular(osg::Material::FRONT_AND_BACK,
                            osg::Vec4f(specular.r() * 0.12f, specular.g() * 0.12f, specular.b() * 0.12f, specular.a()));
                        material->setShininess(osg::Material::FRONT_AND_BACK,
                            std::max(48.f, source.getShininess(osg::Material::FRONT)));
                    }
                    else
                    {
                        // TES4's skin shader lights the complexion with the cell ambient.
                        material->setAmbient(osg::Material::FRONT_AND_BACK, osg::Vec4f(1, 1, 1, 1));
                    }
                    osg::ref_ptr<osg::StateSet> changed = new osg::StateSet(*state, osg::CopyOp::SHALLOW_COPY);
                    changed->setAttribute(material, attribute->second);
                    node.setStateSet(std::move(changed));
                }
                traverse(node);
            }

            const bool mEye;
        };

        template <class T, T (*Loader)(std::istream&)>
        std::shared_ptr<const T> loadCachedFaceGen(const VFS::Manager& vfs, VFS::Path::NormalizedView path)
        {
            static std::mutex mutex;
            static std::unordered_map<std::string, std::shared_ptr<const T>> cache;
            std::lock_guard lock(mutex);
            if (const auto found = cache.find(std::string(path.value())); found != cache.end())
                return found->second;
            const Files::IStreamPtr stream = vfs.find(path);
            if (stream == nullptr)
                return {};
            auto result = std::make_shared<T>(Loader(*stream));
            cache.emplace(path.value(), result);
            return result;
        }

        osg::ref_ptr<osg::Image> applyHeadAge(osg::Image& complexion, const VFS::Path::Normalized& diffuse,
            const std::vector<float>& shape, bool female, Resource::ResourceSystem& resources)
        {
            try
            {
                const auto& vfs = *resources.getVFS();
                const auto control = loadCachedFaceGen<ESM4::FaceGenAgeControl, ESM4::loadFaceGenAgeControl>(
                    vfs, VFS::Path::NormalizedView("facegen/si.ctl"));
                if (!control)
                    return {};
                const float age = std::floor(control->evaluate(shape));
                if (!(age >= 0.f && age <= 100.f))
                    return {};
                const std::string stem = std::string(diffuse.stem()) + (female ? 'f' : 'm');
                // Try the exact age, then progressively younger decade maps.
                for (int year = static_cast<int>(age); year >= 0; year = (year - 1) / 10 * 10)
                {
                    const std::string name = stem + std::to_string(year);
                    const auto path = diffuse.parent() / VFS::Path::Normalized(name + ".dds");
                    if (vfs.exists(path))
                    {
                        const auto detail = resources.getImageManager()->getImage(path);
                        if (detail && detail->valid())
                        {
                            applyTes4FaceAgeDetail(complexion, *detail);
                            const auto normal = diffuse.parent() / VFS::Path::Normalized(name + "_n.dds");
                            if (vfs.exists(normal))
                                return resources.getImageManager()->getImage(normal);
                        }
                        break;
                    }
                    if (year == 0)
                        break;
                }
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Unable to apply FaceGen age detail for " << diffuse << ": " << e.what();
            }
            return {};
        }
    }

    void applyTes4HairTint(osg::Node& node, const osg::Vec4f& color, Resource::SceneManager& scenes)
    {
        scenes.reinstateRemovedState(&node);
        osg::ref_ptr<osg::Material> material = new osg::Material;
        material->setColorMode(osg::Material::OFF);
        material->setAmbient(osg::Material::FRONT_AND_BACK, color);
        material->setDiffuse(osg::Material::FRONT_AND_BACK, color);
        osg::ref_ptr<osg::StateSet> state = node.getStateSet()
            ? new osg::StateSet(*node.getStateSet(), osg::CopyOp::SHALLOW_COPY) : new osg::StateSet;
        suppressFacePartExportLights(*state);
        state->setAttributeAndModes(material, osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);
        node.setStateSet(std::move(state));
        // Templates were compiled before this per-actor material existed.
        // Retaining their colorMode=2 would keep the mesh's cyan vertex colors.
        scenes.recreateShaders(&node);
    }

    std::size_t isolateTes4ActorGeometry(osg::Node& node)
    {
        struct IsolationVisitor : osg::NodeVisitor
        {
            IsolationVisitor()
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
            {
            }

            void apply(osg::Drawable& drawable) override
            {
                auto* geometry = dynamic_cast<osg::Geometry*>(&drawable);
                if (geometry != nullptr)
                {
                    const osg::NodePath& path = getNodePath();
                    if (path.size() > 1)
                    {
                        if (osg::Group* parent = path[path.size() - 2]->asGroup())
                            mGeometry.emplace_back(parent, geometry);
                    }
                }
                traverse(drawable);
            }

            std::vector<std::pair<osg::observer_ptr<osg::Group>, osg::observer_ptr<osg::Geometry>>> mGeometry;
        };

        IsolationVisitor visitor;
        node.accept(visitor);
        std::unordered_map<osg::Geometry*, osg::ref_ptr<osg::Geometry>> clones;
        std::size_t isolated = 0;
        for (const auto& [observedParent, observedGeometry] : visitor.mGeometry)
        {
            osg::Group* parent = observedParent.get();
            osg::Geometry* geometry = observedGeometry.get();
            if (parent == nullptr || geometry == nullptr)
                continue;
            osg::ref_ptr<osg::Geometry>& clone = clones[geometry];
            if (clone == nullptr)
            {
                const osg::CopyOp copyOp(osg::CopyOp::DEEP_COPY_ARRAYS | osg::CopyOp::DEEP_COPY_PRIMITIVES
                    | osg::CopyOp::DEEP_COPY_STATESETS | osg::CopyOp::DEEP_COPY_USERDATA);
                clone = dynamic_cast<osg::Geometry*>(geometry->clone(copyOp));
            }
            if (clone != nullptr && parent->replaceChild(geometry, clone))
                ++isolated;
        }
        return isolated;
    }

    osg::Quat getTes4HeadPartCorrection(const osg::Matrixf& headBindMatrix)
    {
        // TES4 FaceGen head parts use head-origin coordinates whose axes are
        // aligned with the actor. Bip01 Head uses Biped's bone-aligned axes.
        // Cancel only the bind orientation; keeping the bone translation and
        // all later relative animation makes the parts follow the head.
        return headBindMatrix.getRotate().inverse();
    }

    bool shouldCorrectTes4HeadPartOrientation(std::size_t partIndex, const osg::Vec3f& centre)
    {
        // The midline between paired ears is above the head origin. The
        // Khajiit and Orc NIFs rotate it onto the bone's X axis themselves.
        if ((partIndex == ESM4::Race::EarMale || partIndex == ESM4::Race::EarFemale)
            && std::abs(centre.x()) > std::abs(centre.z()))
            return false;
        // Inner-mouth pieces are also authored in Bip01 Head coordinates.
        return partIndex < ESM4::Race::Mouth || partIndex > ESM4::Race::Tongue;
    }

    bool shouldCorrectTes4HeadPartOrientation(
        std::size_t partIndex, std::string_view model, Resource::ResourceSystem& resources)
    {
        if (!model.empty() && (partIndex == ESM4::Race::EarMale || partIndex == ESM4::Race::EarFemale))
        {
            const auto path = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model));
            if (resources.getVFS()->exists(path))
                if (const auto node = resources.getSceneManager()->getTemplate(path))
                    return shouldCorrectTes4HeadPartOrientation(partIndex, node->getBound().center());
        }
        return shouldCorrectTes4HeadPartOrientation(partIndex);
    }

    void configureTes4HeadPartLighting(osg::Node& node, std::size_t partIndex)
    {
        const bool eye = partIndex == ESM4::Race::EyeLeft || partIndex == ESM4::Race::EyeRight;
        const bool ear = partIndex == ESM4::Race::EarMale || partIndex == ESM4::Race::EarFemale;
        if (eye || ear || partIndex == ESM4::Race::Head)
        {
            FaceMaterialVisitor visitor(eye);
            node.accept(visitor);
        }
        if (!eye && !ear)
            return;
        // Assembled facial parts share the actor's scene lighting.
        osg::ref_ptr<osg::StateSet> state = node.getStateSet()
            ? new osg::StateSet(*node.getStateSet(), osg::CopyOp::SHALLOW_COPY) : new osg::StateSet;
        const auto mode = osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE;
        suppressFacePartExportLights(*state);
        if (ear)
            state->addUniform(new osg::Uniform("specStrength", 0.05f), mode);
        node.setStateSet(state);
    }

    osg::ref_ptr<osg::Image> applyTes4FaceGenEgt(const osg::Image& base, const ESM4::FaceGenEgt& egt,
        const std::vector<float>& raceCoefficients, const std::vector<float>& npcCoefficients)
    {
        if (base.s() <= 0 || base.t() <= 0 || egt.mWidth == 0 || egt.mHeight == 0)
            return {};

        const std::size_t pixelCount = static_cast<std::size_t>(egt.mWidth) * egt.mHeight;
        std::vector<osg::Vec3f> deltas(pixelCount, osg::Vec3f());
        for (std::size_t mode = 0; mode < egt.mSymmetricTextures.size(); ++mode)
        {
            const ESM4::FaceGenTextureMode& textureMode = egt.mSymmetricTextures[mode];
            if (textureMode.mRed.size() < pixelCount || textureMode.mGreen.size() < pixelCount
                || textureMode.mBlue.size() < pixelCount)
                return {};
            // EGT RGB modes are stored in byte colour space. Convert the
            // scaled mode back to the normalized colour space used by OSG.
            const float weight
                = faceCoefficient(raceCoefficients, npcCoefficients, mode) * textureMode.mScale / 255.f;
            if (weight == 0.f)
                continue;
            for (std::size_t pixel = 0; pixel < pixelCount; ++pixel)
            {
                deltas[pixel].x() += textureMode.mRed[pixel] * weight;
                deltas[pixel].y() += textureMode.mGreen[pixel] * weight;
                deltas[pixel].z() += textureMode.mBlue[pixel] * weight;
            }
        }

        osg::ref_ptr<osg::Image> image = new osg::Image;
        image->allocateImage(base.s(), base.t(), 1, GL_RGBA, GL_UNSIGNED_BYTE);
        image->setOrigin(base.getOrigin());
        for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(base.t()); ++y)
        {
            // Row zero of an Oblivion EGT corresponds to the bottom row of
            // the diffuse DDS. Convert the base row before resampling.
            const std::uint32_t baseY = base.getOrigin() == osg::Image::TOP_LEFT ? base.t() - 1 - y : y;
            const std::uint32_t egtY = baseY * egt.mHeight / static_cast<std::uint32_t>(base.t());
            for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(base.s()); ++x)
            {
                const std::uint32_t egtX = x * egt.mWidth / static_cast<std::uint32_t>(base.s());
                const std::size_t pixel = static_cast<std::size_t>(egtY) * egt.mWidth + egtX;
                osg::Vec4f color = base.getColor(x, y);
                color.r() = std::clamp(color.r() + deltas[pixel].x(), 0.f, 1.f);
                color.g() = std::clamp(color.g() + deltas[pixel].y(), 0.f, 1.f);
                color.b() = std::clamp(color.b() + deltas[pixel].z(), 0.f, 1.f);
                image->setColor(color, x, y);
            }
        }
        return image;
    }

    void applyTes4FaceAgeDetail(osg::Image& complexion, const osg::Image& detail)
    {
        if (!complexion.valid() || !detail.valid())
            return;
        if (detail.s() >= complexion.s() && detail.t() >= complexion.t()
            && (detail.s() != complexion.s() || detail.t() != complexion.t()))
            complexion.scaleImage(detail.s(), detail.t(), 1);
        for (int y = 0; y < complexion.t(); ++y)
        {
            const int row = complexion.getOrigin() == detail.getOrigin() ? y : complexion.t() - 1 - y;
            const auto dy = static_cast<std::int64_t>(row) * detail.t() / complexion.t();
            for (int x = 0; x < complexion.s(); ++x)
            {
                const auto dx = static_cast<std::int64_t>(x) * detail.s() / complexion.s();
                const auto scale = detail.getColor(static_cast<unsigned>(dx), static_cast<unsigned>(dy));
                auto color = complexion.getColor(x, y);
                for (unsigned channel = 0; channel < 3; ++channel)
                    color[channel] = std::min(1.f, color[channel] * 4.f * scale[channel]);
                complexion.setColor(color, x, y);
            }
        }
    }

    bool applyTes4FaceGenEgm(osg::Geometry& geometry, const ESM4::FaceGenEgm& egm,
        const std::vector<float>& symmetric, const std::vector<float>& asymmetric)
    {
        osg::ref_ptr<osg::Vec3Array> vertices = cloneVertices(geometry);
        // EGM contains the TRI base vertices followed by auxiliary vertices
        // for statistical morphs such as the four eye-look targets. The NIF
        // contains the base mesh only, so its vertex array is a valid prefix.
        if (vertices == nullptr || vertices->size() > egm.mVertexCount)
            return false;
        const auto apply = [&](const std::vector<ESM4::FaceGenMorph>& morphs, const std::vector<float>& values) {
            for (std::size_t mode = 0; mode < morphs.size() && mode < values.size(); ++mode)
            {
                const ESM4::FaceGenMorph& morph = morphs[mode];
                if (morph.mVertices.size() < vertices->size())
                    return false;
                const float weight = values[mode] * morph.mScale;
                if (weight == 0.f)
                    continue;
                for (std::size_t vertex = 0; vertex < vertices->size(); ++vertex)
                {
                    const ESM4::FaceGenDelta& delta = morph.mVertices[vertex];
                    (*vertices)[vertex] += osg::Vec3f(delta.x, delta.y, delta.z) * weight;
                }
            }
            return true;
        };
        if (!apply(egm.mSymmetricMorphs, symmetric) || !apply(egm.mAsymmetricMorphs, asymmetric))
            return false;
        vertices->dirty();
        // A rig can still share the template's normal and texture arrays.
        // Never register an individual face's vertices in that shared VBO
        // while another instance or the compile thread is drawing from it.
        osg::ref_ptr<osg::VertexBufferObject> buffer = new osg::VertexBufferObject;
        buffer->setUsage(GL_DYNAMIC_DRAW_ARB);
        vertices->setVertexBufferObject(buffer);
        geometry.setVertexArray(vertices);
        geometry.dirtyBound();
        geometry.dirtyGLObjects();
        return true;
    }

    std::size_t replaceTes4ClothingSkin(osg::Node& node, const ESM4::Race& race, bool female,
        const std::function<osg::ref_ptr<osg::Image>(std::size_t)>& resolve)
    {
        struct SkinVisitor : osg::NodeVisitor
        {
            const ESM4::Race& mRace;
            bool mFemale;
            const std::function<osg::ref_ptr<osg::Image>(std::size_t)>& mResolve;
            std::size_t mCount = 0;

            SkinVisitor(const ESM4::Race& race, bool female,
                const std::function<osg::ref_ptr<osg::Image>(std::size_t)>& resolve)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                , mRace(race)
                , mFemale(female)
                , mResolve(resolve)
            {
                setNodeMaskOverride(~0u);
            }

            void apply(osg::Node& part) override
            {
                const osg::StateSet* state = part.getStateSet();
                const auto* texture = state ? dynamic_cast<const osg::Texture2D*>(
                    state->getTextureAttribute(0, osg::StateAttribute::TEXTURE)) : nullptr;
                const osg::Image* image = texture ? texture->getImage() : nullptr;
                if (image)
                {
                    const VFS::Path::Normalized path(image->getFileName());
                    const auto& body = mFemale ? mRace.mBodyPartsFemale : mRace.mBodyPartsMale;
                    static constexpr std::array<std::string_view, 4> names = {"upperbody", "leg", "hand", "foot"};
                    for (std::size_t index = 0; index < std::min<std::size_t>(body.size(), ESM4::Race::NumBodyParts); ++index)
                    {
                        const VFS::Path::Normalized racePath(body[index].texture.empty()
                                || VFS::Path::Normalized(body[index].texture).view().starts_with("textures/")
                            ? body[index].texture : "textures/" + body[index].texture);
                        const bool raceSkin = !racePath.empty() && path == racePath;
                        // Stock outfits reference Imperial skin even on other
                        // races. Do not classify arbitrary clothing by basename.
                        const bool stockSkin = index < names.size() && path.view().starts_with("textures/characters/")
                            && (path.stem() == std::string(names[index]) + "male"
                                || path.stem() == std::string(names[index]) + "female");
                        if (!raceSkin && !stockSkin)
                            continue;
                        if (osg::ref_ptr<osg::Image> skin = mResolve(index))
                        {
                            osg::ref_ptr<osg::Texture2D> replacement
                                = new osg::Texture2D(*texture, osg::CopyOp::SHALLOW_COPY);
                            replacement->setImage(std::move(skin));
                            osg::ref_ptr<osg::StateSet> changed
                                = new osg::StateSet(*state, osg::CopyOp::SHALLOW_COPY);
                            changed->setTextureAttribute(0, replacement,
                                state->getTextureAttributePair(0, osg::StateAttribute::TEXTURE)->second);
                            part.setStateSet(std::move(changed));
                            ++mCount;
                        }
                        break;
                    }
                }
                traverse(part);
            }
        } visitor(race, female, resolve);
        node.accept(visitor);
        return visitor.mCount;
    }

    void applyTes4ClothingSkin(osg::Node& node, const ESM4::Npc& traits,
        const ESM4::Race& race, bool female, Resource::ResourceSystem& resources)
    {
        const auto& body = female ? race.mBodyPartsFemale : race.mBodyPartsMale;
        std::array<osg::ref_ptr<osg::Image>, ESM4::Race::NumBodyParts> images;
        std::array<bool, ESM4::Race::NumBodyParts> resolved{};
        replaceTes4ClothingSkin(node, race, female, [&](std::size_t index) -> osg::ref_ptr<osg::Image> {
            if (resolved[index])
                return images[index];
            resolved[index] = true;
            if (body[index].texture.empty())
                return {};
            try
            {
                const auto path = Misc::ResourceHelpers::correctTexturePath(
                    VFS::Path::Normalized(body[index].texture), *resources.getVFS());
                const auto base = resources.getImageManager()->getImage(path);
                if (!base)
                    return {};
                images[index] = base;
                const VFS::Path::Normalized egtPath(index == ESM4::Race::UpperBody
                        ? (female ? "meshes/characters/_male/upperbodyhumanfemale.egt"
                                  : "meshes/characters/_male/upperbodyhumanmale.egt")
                        : "meshes/characters/_male/body.egt");
                if (const auto egt = loadCachedFaceGen<ESM4::FaceGenEgt, ESM4::loadFaceGenEgt>(
                        *resources.getVFS(), egtPath))
                {
                    const auto& coefficients = female && !race.mSymTextureModeCoeffFemale.empty()
                        ? race.mSymTextureModeCoeffFemale : race.mSymTextureModeCoefficients;
                    if (auto tinted = applyTes4FaceGenEgt(*base, *egt, coefficients, traits.mSymTextureModeCoefficients))
                        images[index] = std::move(tinted);
                }
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Unable to apply clothed TES4 skin " << body[index].texture << ": " << e.what();
            }
            return images[index];
        });
    }

    void applyTes4FaceGen(std::string_view model, osg::Node& node, const ESM4::Npc& traits,
        const ESM4::Race& race, bool isFemale, std::string_view texture, Tes4FaceGenPart part,
        Resource::ResourceSystem* resourceSystem, std::vector<Tes4FaceMorph>& morphs)
    {
        const VFS::Path::Normalized requested(model);
        const VFS::Path::Normalized source = requested.view().starts_with("meshes/")
            ? requested
            : Misc::ResourceHelpers::correctMeshPath(requested);
        VFS::Path::Normalized egmPath(source);
        egmPath.changeExtension(VFS::Path::ExtensionView("egm"));
        VFS::Path::Normalized triPath(source);
        triPath.changeExtension(VFS::Path::ExtensionView("tri"));
        VFS::Path::Normalized egtPath(source);
        egtPath.changeExtension(VFS::Path::ExtensionView("egt"));
        if (part == Tes4FaceGenPart::Body && !resourceSystem->getVFS()->exists(egtPath))
        {
            const bool upperBody = source.stem().find("upperbody") != std::string_view::npos;
            egtPath = VFS::Path::Normalized(upperBody
                    ? (isFemale ? "meshes/characters/_male/upperbodyhumanfemale.egt"
                                : "meshes/characters/_male/upperbodyhumanmale.egt")
                    : "meshes/characters/_male/body.egt");
        }

        std::vector<float> symmetric;
        const std::vector<float>& raceSymmetric
            = isFemale && !race.mSymShapeModeCoeffFemale.empty() ? race.mSymShapeModeCoeffFemale
                                                                  : race.mSymShapeModeCoefficients;
        const std::vector<float>& raceAsymmetric
            = isFemale && !race.mAsymShapeModeCoeffFemale.empty() ? race.mAsymShapeModeCoeffFemale
                                                                   : race.mAsymShapeModeCoefficients;
        const std::size_t symmetricCount = std::max(raceSymmetric.size(), traits.mSymShapeModeCoefficients.size());
        const std::size_t asymmetricCount = std::max(raceAsymmetric.size(), traits.mAsymShapeModeCoefficients.size());
        symmetric.resize(symmetricCount);
        std::vector<float> asymmetric(asymmetricCount);
        for (std::size_t i = 0; i < symmetric.size(); ++i)
            symmetric[i] = faceCoefficient(raceSymmetric, traits.mSymShapeModeCoefficients, i);
        for (std::size_t i = 0; i < asymmetric.size(); ++i)
            asymmetric[i] = faceCoefficient(raceAsymmetric, traits.mAsymShapeModeCoefficients, i);

        if (!texture.empty())
        {
            try
            {
                const std::shared_ptr<const ESM4::FaceGenEgt> cached
                    = loadCachedFaceGen<ESM4::FaceGenEgt, ESM4::loadFaceGenEgt>(
                        *resourceSystem->getVFS(), egtPath);
                if (cached != nullptr)
                {
                    const ESM4::FaceGenEgt& egt = *cached;
                    const std::vector<float>& raceTexture = isFemale && !race.mSymTextureModeCoeffFemale.empty()
                        ? race.mSymTextureModeCoeffFemale
                        : race.mSymTextureModeCoefficients;
                    const VFS::Path::Normalized corrected = Misc::ResourceHelpers::correctTexturePath(
                        VFS::Path::Normalized(texture), *resourceSystem->getVFS());
                    const osg::ref_ptr<osg::Image> base = resourceSystem->getImageManager()->getImage(corrected);
                    if (base != nullptr)
                    {
                        osg::ref_ptr<osg::Image> image = applyTes4FaceGenEgt(
                            *base, egt, raceTexture, traits.mSymTextureModeCoefficients);
                        if (image != nullptr)
                        {
                            osg::ref_ptr<osg::Image> normal;
                            if (part == Tes4FaceGenPart::Head)
                                normal = applyHeadAge(*image, corrected, symmetric, isFemale, *resourceSystem);
                            overrideAllTextures(std::move(image), resourceSystem, node, normal.get());
                        }
                    }
                }
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Unable to apply FaceGen EGT " << egtPath << ": " << e.what();
            }
        }

        GeometryVisitor visitor;
        node.accept(visitor);
        try
        {
            const std::shared_ptr<const ESM4::FaceGenEgm> egm
                = loadCachedFaceGen<ESM4::FaceGenEgm, ESM4::loadFaceGenEgm>(*resourceSystem->getVFS(), egmPath);
            if (egm != nullptr)
            {
                std::size_t incompatible = 0;
                for (const osg::observer_ptr<SceneUtil::RigGeometry>& rig : visitor.mRigs)
                {
                    if (rig == nullptr || rig->getSourceGeometry() == nullptr)
                        continue;
                    osg::ref_ptr<osg::Geometry> geometry
                        = new osg::Geometry(*rig->getSourceGeometry(), osg::CopyOp::SHALLOW_COPY);
                    if (applyTes4FaceGenEgm(*geometry, *egm, symmetric, asymmetric))
                        rig->setSourceGeometry(std::move(geometry));
                    else
                        ++incompatible;
                }
                for (const osg::observer_ptr<osg::Geometry>& geometry : visitor.mGeometry)
                    if (geometry != nullptr)
                    {
                        if (!applyTes4FaceGenEgm(*geometry, *egm, symmetric, asymmetric))
                            ++incompatible;
                    }
                if (incompatible != 0)
                    Log(Debug::Warning) << "Unable to apply FaceGen EGM " << egmPath << " to " << incompatible
                                        << " geometry object(s) with incompatible vertex layouts";
            }
        }
        catch (const std::exception& e)
        {
            Log(Debug::Warning) << "Unable to apply FaceGen EGM " << egmPath << ": " << e.what();
        }

        try
        {
            const std::shared_ptr<const ESM4::FaceGenTri> tri
                = loadCachedFaceGen<ESM4::FaceGenTri, ESM4::loadFaceGenTri>(*resourceSystem->getVFS(), triPath);
            if (tri == nullptr)
                return;
            const auto registerMorphs = [&](osg::Geometry* geometry) {
                if (geometry == nullptr)
                    return;
                osg::ref_ptr<osg::Vec3Array> base = cloneVertices(*geometry);
                if (base == nullptr || base->size() != tri->mVertices.size())
                    return;

                Tes4FaceMorph tracked;
                tracked.mGeometry = geometry;
                tracked.mBaseVertices = base;
                for (const ESM4::FaceGenMorph& target : tri->mMorphs)
                {
                    osg::ref_ptr<osg::Vec3Array> offsets = new osg::Vec3Array(target.mVertices.size());
                    for (std::size_t i = 0; i < target.mVertices.size(); ++i)
                    {
                        const ESM4::FaceGenDelta& delta = target.mVertices[i];
                        (*offsets)[i].set(
                            delta.x * target.mScale, delta.y * target.mScale, delta.z * target.mScale);
                    }
                    // Hair length belongs to the persistent base, independent
                    // of visemes, blinking and expression animation.
                    if (Misc::StringUtils::ciEqual(target.mName, "HairMorph"))
                    {
                        const float length = std::isfinite(traits.mHairLength)
                            ? std::clamp(traits.mHairLength, 0.f, 1.f) : 0.f;
                        for (std::size_t i = 0; i < base->size(); ++i)
                            (*base)[i] += (*offsets)[i] * length;
                        geometry->setVertexArray(new osg::Vec3Array(*base));
                        geometry->dirtyBound();
                        continue;
                    }
                    tracked.mOffsets.emplace_back(std::move(offsets));
                    tracked.mNames.push_back(Misc::StringUtils::lowerCase(target.mName));
                }
                morphs.emplace_back(std::move(tracked));
            };
            for (const osg::observer_ptr<SceneUtil::RigGeometry>& rig : visitor.mRigs)
            {
                if (rig != nullptr)
                {
                    const osg::ref_ptr<osg::Geometry> sourceGeometry = rig->getSourceGeometry();
                    registerMorphs(sourceGeometry.get());
                }
            }
            for (const osg::observer_ptr<osg::Geometry>& geometry : visitor.mGeometry)
                registerMorphs(geometry.get());
        }
        catch (const std::exception& e)
        {
            Log(Debug::Warning) << "Unable to apply FaceGen TRI " << triPath << ": " << e.what();
        }
    }

    float getTes4FaceMorphWeight(std::string_view name, std::string_view active, std::string_view next,
        float visemeBlend, float speechWeight, float blink)
    {
        if (name.find("blink") != std::string_view::npos || name.find("eyes closed") != std::string_view::npos)
            return blink;
        if (speechWeight <= 0.f)
            return 0.f;

        float weight = 0.f;
        // FaceGen phoneme channels are exact names (for example "i" and "r").
        // Substring matching also selects expression channels such as DispAnger,
        // Surprise and BrowInRight, which can combine into an invalid face mesh.
        if (name == active)
            weight += speechWeight * (1.f - visemeBlend);
        if (name == next)
            weight += speechWeight * visemeBlend;
        return weight;
    }

    float persuasionWeight(std::string_view channel, int reaction)
    {
        switch (reaction)
        {
            case -2: return channel == "dispanger4" ? 1.f : 0.f;
            case -1: return channel == "dispanger2" ? 1.f : 0.f;
            case 1: return channel == "disphappy2" ? 1.f : 0.f;
            case 2: return channel == "disphappy4" ? 1.f : 0.f;
            default: return 0.f;
        }
    }

    void animateTes4FaceGen(std::vector<Tes4FaceMorph>& morphs, float faceTime, bool speaking,
        bool hasLipCompanion, float loudness, float speechTime, int reaction)
    {
        static constexpr std::array<std::string_view, 16> phonemes
            = { "aah", "bigaah", "bmp", "chjsh", "dst", "eee", "eh", "fv", "i", "k", "n", "oh",
                  "oohq", "r", "th", "w" };
        const float visemePosition = std::max(0.f, speechTime) * 12.f;
        const std::size_t visemeIndex = static_cast<std::size_t>(visemePosition) % phonemes.size();
        const std::string_view active = phonemes[visemeIndex];
        const std::string_view next = phonemes[(visemeIndex + 1) % phonemes.size()];
        const float visemeBlend = visemePosition - std::floor(visemePosition);
        const float speechWeight = speaking && hasLipCompanion ? std::clamp(loudness * 2.f, 0.f, 1.f) : 0.f;
        const float blinkPhase = std::fmod(faceTime, 4.3f);
        const float blink = blinkPhase < 0.15f ? std::sin(blinkPhase / 0.15f * 3.14159265f) : 0.f;
        for (Tes4FaceMorph& tracked : morphs)
        {
            osg::Geometry* geometry = tracked.mGeometry.get();
            osg::Vec3Array* vertices = geometry != nullptr
                ? dynamic_cast<osg::Vec3Array*>(geometry->getVertexArray())
                : nullptr;
            if (vertices == nullptr || tracked.mBaseVertices == nullptr
                || vertices->size() != tracked.mBaseVertices->size())
                continue;
            *vertices = *tracked.mBaseVertices;
            for (std::size_t i = 0; i < tracked.mNames.size() && i < tracked.mOffsets.size(); ++i)
            {
                const std::string& name = tracked.mNames[i];
                const float weight
                    = getTes4FaceMorphWeight(name, active, next, visemeBlend, speechWeight, blink)
                    + persuasionWeight(name, reaction);
                if (weight == 0.f)
                    continue;
                const osg::Vec3Array& offsets = *tracked.mOffsets[i];
                for (std::size_t vertex = 0; vertex < vertices->size(); ++vertex)
                    (*vertices)[vertex] += offsets[vertex] * weight;
            }
            vertices->dirty();
            geometry->dirtyBound();
            geometry->dirtyGLObjects();
        }
    }

    bool OblivionNpcAnimation::beginStandingDialogue()
    {
        // Preserve special poses (sleep, furniture, scripted idles) and only replace a
        // standing movement or weapon pose. The original playback stays underneath.
        if (mPackageSeat)
            return false;
        if (mDialogueIdle)
            return true;
        if (!hasAnimation("dialoguestandingidle"))
            return false;
        constexpr std::array standingGroups{ "idle", "onehandidle", "twohandidle", "handtohandidle",
            "walkforward", "runforward", "walkback", "runback", "walkleft", "walkright" };
        const auto lowerBody = getActiveGroup(BoneGroup_LowerBody);
        if (std::find(standingGroups.begin(), standingGroups.end(), lowerBody) == standingGroups.end())
            return false;
        play("dialoguestandingidle", MWMechanics::Priority_Dialogue, BlendMask_All, false, 1.f,
            "start", "stop", 0.f, std::numeric_limits<std::uint32_t>::max(), true);
        mDialogueIdle = isPlaying("dialoguestandingidle");
        if (!mDialogueIdle)
            return false;
        mRestoreDialogueWeapon = mShowWeapon;
        if (mShowWeapon)
            showWeapons(false);
        return true;
    }

    void OblivionNpcAnimation::lightDialoguePortrait()
    {
        auto* state = mInsert->getOrCreateStateSet();
        if (!state->getUniform("nifEmbeddedLightAmbient"))
        {
            // This fill adds to the room lights and the head mesh's own lighting.
            mDialogueAmbient = new osg::Uniform("nifEmbeddedLightAmbient", osg::Vec4f(0.22f, 0.21f, 0.20f, 0.f));
            state->addUniform(mDialogueAmbient, osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);
        }
    }

    void OblivionNpcAnimation::endDialoguePresentation()
    {
        if (mDialogueAmbient)
        {
            mInsert->getOrCreateStateSet()->removeUniform(mDialogueAmbient);
            mDialogueAmbient = nullptr;
        }
        if (!mDialogueIdle)
            return;
        disable("dialoguestandingidle");
        mDialogueIdle = false;
        if (mRestoreDialogueWeapon)
            showWeapons(true);
        mRestoreDialogueWeapon = false;
    }

    osg::Vec3f OblivionNpcAnimation::runAnimation(float timepassed)
    {
        const osg::Vec3f movement = Animation::runAnimation(timepassed);
        if (mVisualAbility)
            mVisualAbility->advance(*mObjectRoot, timepassed);
        updateFace(timepassed);
        applyRagdollPose();
        return movement;
    }

    void OblivionNpcAnimation::updateFace(float timepassed, int reaction)
    {
        mFaceAnimationTime += timepassed;
        MWBase::SoundManager* soundManager = MWBase::Environment::get().getSoundManager();
        const float loudness = soundManager->getSaySoundLoudness(mPtr);
        const bool speaking = soundManager->sayActive(mPtr);
        const VFS::Path::Normalized voice = soundManager->getSaySoundFile(mPtr);
        if (voice != mVoiceFile)
        {
            mVoiceFile = voice;
            mHasLipCompanion = false;
            if (!voice.empty())
            {
                VFS::Path::Normalized lip(voice);
                lip.changeExtension(VFS::Path::ExtensionView("lip"));
                if (const Files::IStreamPtr stream = mResourceSystem->getVFS()->find(lip))
                {
                    try
                    {
                        const ESM4::FaceGenLip header = ESM4::loadFaceGenLip(*stream);
                        mHasLipCompanion = true;
                        Log(Debug::Info) << "M11 lip companion: ref=" << mPtr.getCellRef().getRefId()
                                         << " voice=" << voice << " lip=" << lip
                                         << " duration_ticks=" << header.mDurationTicks
                                         << " curves=" << header.mCurveCount
                                         << " facefx_bytes=" << header.mPayload.size();
                    }
                    catch (const std::exception& e)
                    {
                        Log(Debug::Warning) << "Unable to validate FaceFX lip companion " << lip << ": " << e.what();
                    }
                }
            }
        }
        const float speechTime = speaking ? soundManager->getSaySoundOffset(mPtr) : mFaceAnimationTime;
        animateTes4FaceGen(
            mFaceMorphs, mFaceAnimationTime, speaking, mHasLipCompanion, loudness, speechTime, reaction);
    }

    namespace
    {
        template <class NodeMap>
        std::size_t applyTes4Ragdoll(const ESM4::RagdollPose* pose, const NodeMap& nodes, osg::Group* objectRoot)
        {
            if (pose == nullptr || objectRoot == nullptr)
                return 0;
            std::size_t applied = 0;
            const auto applyTransform = [&](osg::MatrixTransform* node, const std::array<float, 3>& position,
                                            const std::array<float, 3>& angles) {
                if (node == nullptr)
                    return false;
                // XRGD uses the same Euler convention as TES4 DATA: inverse
                // axes and Z/Y/X composition when converted to OSG space.
                const osg::Quat rotation = osg::Quat(angles[2], osg::Vec3f(0, 0, -1))
                    * osg::Quat(angles[1], osg::Vec3f(0, -1, 0))
                    * osg::Quat(angles[0], osg::Vec3f(-1, 0, 0));
                if (auto* nifTransform = dynamic_cast<NifOsg::MatrixTransform*>(node))
                {
                    nifTransform->setRotation(rotation);
                    nifTransform->setTranslation(osg::Vec3f(position[0], position[1], position[2]));
                }
                else
                    node->setMatrix(osg::Matrixf::rotate(rotation)
                        * osg::Matrixf::translate(position[0], position[1], position[2]));
                return true;
            };
            if (const auto root = nodes.find("bip01"); root != nodes.end() && root->second != nullptr)
            {
                if (applyTransform(root->second, pose->mRootPosition, pose->mRootRotation))
                    ++applied;
            }
            for (const ESM4::RagdollTransform& transform : pose->mBones)
            {
                const std::string_view boneName = ESM4::getTes4RagdollBoneName(transform.mBone);
                if (boneName.empty())
                    continue;
                const auto found = nodes.find(Misc::StringUtils::lowerCase(boneName));
                if (found == nodes.end() || found->second == nullptr)
                    continue;
                // XRGD stores the saved local pose for each Havok-backed biped
                // node. Intermediary NIF-only nodes (clavicles and neck links)
                // keep their bind transforms while the mapped child receives
                // its saved local translation and articulation.
                if (applyTransform(found->second, transform.mPosition, transform.mRotation))
                    ++applied;
            }
            return applied;
        }
    }

    std::size_t OblivionNpcAnimation::applyRagdollPose()
    {
        if (hasPhysicalPose())
            return 0;
        return applyTes4Ragdoll(mPtr.getCellRef().getRagdollPose(), getNodeMap(), mObjectRoot);
    }

    void OblivionNpcAnimation::updatePartsTES4(const ESM4::Npc& traits)
    {
        const ESM4::Race* race = MWClass::OblivionNpc::getRace(mPtr);
        if (race == nullptr)
            return;
        bool isFemale = MWClass::OblivionNpc::isFemale(mPtr);

        struct Equipment
        {
            std::string_view mModel;
            std::uint32_t mSlots = 0;
            const ESM4::Armor* mArmor = nullptr;
        };
        std::vector<Equipment> equipment;
        const auto runtimeEquipment
            = MWWorld::Game::referenceEquipment(*static_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld())), mPtr);
        if (runtimeEquipment)
        {
            const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
            for (const auto& [id, slots] : *runtimeEquipment)
            {
                if (const ESM4::Armor* armor = store.get<ESM4::Armor>().search(id))
                    equipment.push_back({ chooseTes4EquipmentModel(armor, isFemale), slots, armor });
                else if (const ESM4::Clothing* clothing = store.get<ESM4::Clothing>().search(id))
                    equipment.push_back({ chooseTes4EquipmentModel(clothing, isFemale), slots });
                else if (const ESM4::Light* light = store.get<ESM4::Light>().search(id); light && !light->mModel.empty())
                {
                    const auto path = Misc::ResourceHelpers::correctMeshPath(light->mModel.getNormalized());
                    try
                    {
                        auto node = attachOblivionRigidPart(*mResourceSystem, path, *mObjectRoot);
                        mParts.emplace_back(std::make_unique<PartHolder>(node));
                        if (auto* group = node->asGroup())
                            addExtraLight(group, MWRender::sceneLight(*light));
                    }
                    catch (const std::exception& e)
                    {
                        Log(Debug::Warning) << "Unable to attach ESM4 carried light " << path << ": " << e.what();
                    }
                }
            }
        }
        else
        {
            for (const ESM4::Armor* armor : MWClass::OblivionNpc::getEquippedArmor(mPtr))
                equipment.push_back({ chooseTes4EquipmentModel(armor, isFemale), armor->mArmorFlags & 0xffffu, armor });
            for (const ESM4::Clothing* clothing : MWClass::OblivionNpc::getEquippedClothing(mPtr))
                equipment.push_back(
                    { chooseTes4EquipmentModel(clothing, isFemale), clothing->mClothingFlags & 0xffffu });
        }

        std::uint32_t covered = 0;
        std::set<std::string, std::less<>> attachedModels;
        for (const Equipment& item : equipment)
        {
            // Resolve mutually exclusive biped slots deterministically and
            // never attach the same mesh twice through inventory plus outfit.
            if (item.mModel.empty() || (item.mSlots != 0 && (item.mSlots & ~covered) == 0))
                continue;
            const VFS::Path::Normalized normalized(item.mModel);
            if (!attachedModels.emplace(normalized.value()).second)
                continue;
            if (item.mSlots & ESM4::Armor::TES4_Shield)
            {
                if (MWMechanics::hasTwoHandedWeaponEquipped(mPtr.getClass().getInventoryStore(mPtr)))
                    continue;
                const auto path = Misc::ResourceHelpers::correctMeshPath(normalized);
                try
                {
                    const auto file = mResourceSystem->getNifFileManager()->get(path);
                    const auto model = mResourceSystem->getSceneManager()->getTemplate(path);
                    auto node = attachOblivionRigidPart(*file, model,
                        *mResourceSystem->getSceneManager(), *mObjectRoot);
                    isolateTes4ActorGeometry(*node);
                    mParts.emplace_back(std::make_unique<PartHolder>(node));
                    // Bind only the exact live left-slot instance represented by
                    // this native record. Body/outfit entries are not an inventory authority.
                    auto& inventory = mPtr.getClass().getInventoryStore(mPtr);
                    const auto shield = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
                    if (item.mArmor && shield != inventory.end() && shield->getType() == ESM::REC_ARMO
                        && shield->getCellRef().getRefId() == ESM::RefId(item.mArmor->mId)
                        && shield->get<ESM::Armor>()->mBase->mData.mType == ESM::Armor::Shield)
                    {
                        mCarriedShield = *shield;
                        mCarriedShieldNode = findOblivionModelRoot(*file, *node);
                        mCarriedShieldStorageIdentity = inventory.prepareStorageIdentity();
                        mShieldDropAnchor = findOblivionSkeletonNode(*mObjectRoot, "Bip01 L ForearmTwist");
                        mCarriedShieldModel = path;
                        mCarriedShieldRecordModel = item.mModel;
                        mCarriedShieldSourceHash = file->mHash;
                        mShieldBindingIdentity = std::make_shared<const char>(0);
                    }
                    Log(Debug::Info) << "M15 carried shield attached: ref=" << mPtr.getCellRef().getRefId()
                                     << " model=" << path;
                }
                catch (const std::exception& e)
                {
                    Log(Debug::Warning) << "Unable to attach ESM4 carried shield " << path << ": " << e.what();
                }
            }
            else if (auto node = insertPart(item.mModel,
                         (item.mSlots & (ESM4::Armor::TES4_Head | ESM4::Armor::TES4_Hair))
                             ? "Bip01 Head" : std::string_view{}))
                applyTes4ClothingSkin(*node, traits, *race, isFemale, *mResourceSystem);
            covered |= item.mSlots;
        }

        static constexpr std::array<std::uint32_t, ESM4::Race::NumBodyParts> bodySlots = {
            ESM4::Armor::TES4_UpperBody, ESM4::Armor::TES4_LowerBody, ESM4::Armor::TES4_Hands,
            ESM4::Armor::TES4_Feet, ESM4::Armor::TES4_Tail
        };
        const auto& bodyParts = isFemale ? race->mBodyPartsFemale : race->mBodyPartsMale;
        for (std::size_t i = 0; i < bodyParts.size() && i < bodySlots.size(); ++i)
            if ((covered & bodySlots[i]) == 0)
            {
                const std::string_view model
                    = bodyParts[i].mesh.empty() ? defaultTes4BodyMesh(i, isFemale) : bodyParts[i].mesh;
                if (osg::ref_ptr<osg::Node> node = insertPart(model, {}, bodyParts[i].texture))
                    applyTes4FaceGen(model, *node, traits, *race, isFemale, bodyParts[i].texture, Tes4FaceGenPart::Body,
                        mResourceSystem, mFaceMorphs);
            }

        const auto& headParts = isFemale && !race->mHeadPartsFemale.empty() ? race->mHeadPartsFemale : race->mHeadParts;
        if ((covered & ESM4::Armor::TES4_Head) == 0)
        {
            for (std::size_t i = 0; i < headParts.size(); ++i)
            {
                if ((i == ESM4::Race::EarMale && isFemale) || (i == ESM4::Race::EarFemale && !isFemale))
                    continue;
                const ESM4::Race::BodyPart& part = headParts[i];
                std::string_view texture = part.texture;
                if ((i == ESM4::Race::EyeLeft || i == ESM4::Race::EyeRight) && !traits.mEyes.isZeroOrUnset())
                {
                    const MWWorld::ESMStore* store = MWBase::Environment::get().getESMStore();
                    if (const ESM4::Eyes* eyes = store->get<ESM4::Eyes>().search(traits.mEyes))
                        texture = eyes->mIcon;
                }
                if (osg::ref_ptr<osg::Node> node = insertPart(part.mesh, "Bip01 Head", texture,
                        shouldCorrectTes4HeadPartOrientation(i, part.mesh, *mResourceSystem)))
                {
                    applyTes4FaceGen(part.mesh, *node, traits, *race, isFemale, texture,
                        i == ESM4::Race::Head ? Tes4FaceGenPart::Head : Tes4FaceGenPart::Other,
                        mResourceSystem, mFaceMorphs);
                    configureTes4HeadPartLighting(*node, i);
                }
            }
        }

        const ESM::FormId hairId
            = traits.mHair.isZeroOrUnset() ? race->mDefaultHair[isFemale ? 1 : 0] : traits.mHair;
        if ((covered & (ESM4::Armor::TES4_Head | ESM4::Armor::TES4_Hair)) == 0 && !hairId.isZeroOrUnset())
        {
            const MWWorld::ESMStore* store = MWBase::Environment::get().getESMStore();
            if (const ESM4::Hair* hair = store->get<ESM4::Hair>().search(hairId))
            {
                if (osg::ref_ptr<osg::Node> node
                    = insertPart(hair->mModel.getOriginal(), "Bip01 Head", hair->mIcon, true))
                {
                    applyTes4FaceGen(hair->mModel.getOriginal(), *node, traits, *race, isFemale, {}, Tes4FaceGenPart::Other,
                        mResourceSystem, mFaceMorphs);
                    const osg::Vec4f color(traits.mHairColour.red / 255.f, traits.mHairColour.green / 255.f,
                        traits.mHairColour.blue / 255.f, 1.f);
                    applyTes4HairTint(*node, color, *mResourceSystem->getSceneManager());
                }
            }
            else
                Log(Debug::Error) << "Hair not found: " << ESM::RefId(hairId);
        }
    }

    void OblivionNpcAnimation::insertHeadParts(
        const std::vector<ESM::FormId>& partIds, std::set<uint32_t>& usedHeadPartTypes)
    {
        const MWWorld::ESMStore* store = MWBase::Environment::get().getESMStore();
        for (ESM::FormId partId : partIds)
        {
            if (partId.isZeroOrUnset())
                continue;
            const ESM4::HeadPart* part = store->get<ESM4::HeadPart>().search(partId);
            if (!part)
            {
                Log(Debug::Error) << "Head part not found: " << ESM::RefId(partId);
                continue;
            }
            if (usedHeadPartTypes.emplace(part->mType).second)
                insertPart(part->mModel.getOriginal());
        }
    }

    void OblivionNpcAnimation::updatePartsTES5(const ESM4::Npc& traits)
    {
        const MWWorld::ESMStore* store = MWBase::Environment::get().getESMStore();

        const ESM4::Race* race = MWClass::OblivionNpc::getRace(mPtr);
        bool isFemale = MWClass::OblivionNpc::isFemale(mPtr);

        std::vector<const ESM4::ArmorAddon*> armorAddons;

        auto findArmorAddons = [&](const ESM4::Armor* armor) {
            for (ESM::FormId armaId : armor->mAddOns)
            {
                if (armaId.isZeroOrUnset())
                    continue;
                const ESM4::ArmorAddon* arma = store->get<ESM4::ArmorAddon>().search(armaId);
                if (!arma)
                {
                    Log(Debug::Error) << "ArmorAddon not found: " << ESM::RefId(armaId);
                    continue;
                }
                bool compatibleRace = arma->mRacePrimary == traits.mRace;
                for (auto r : arma->mRaces)
                    if (r == traits.mRace)
                        compatibleRace = true;
                if (compatibleRace)
                    armorAddons.push_back(arma);
            }
        };

        for (const ESM4::Armor* armor : MWClass::OblivionNpc::getEquippedArmor(mPtr))
            findArmorAddons(armor);
        if (!traits.mWornArmor.isZeroOrUnset())
        {
            if (const ESM4::Armor* armor = store->get<ESM4::Armor>().search(traits.mWornArmor))
                findArmorAddons(armor);
            else
                Log(Debug::Error) << "Worn armor not found: " << ESM::RefId(traits.mWornArmor);
        }
        if (!race->mSkin.isZeroOrUnset())
        {
            if (const ESM4::Armor* armor = store->get<ESM4::Armor>().search(race->mSkin))
                findArmorAddons(armor);
            else
                Log(Debug::Error) << "Skin not found: " << ESM::RefId(race->mSkin);
        }

        if (isFemale)
            std::sort(armorAddons.begin(), armorAddons.end(),
                [](auto x, auto y) { return x->mFemalePriority > y->mFemalePriority; });
        else
            std::sort(armorAddons.begin(), armorAddons.end(),
                [](auto x, auto y) { return x->mMalePriority > y->mMalePriority; });

        uint32_t usedParts = 0;
        for (const ESM4::ArmorAddon* arma : armorAddons)
        {
            const uint32_t covers = arma->mBodyTemplate.bodyPart;
            // if body is already covered, skip to avoid clipping
            if (covers & usedParts & ESM4::Armor::TES5_Body)
                continue;
            // if covers at least something that wasn't covered before - add model
            if (covers & ~usedParts)
            {
                usedParts |= covers;
                insertPart(isFemale ? arma->mModelFemale.getOriginal() : arma->mModelMale.getOriginal());
            }
        }

        std::set<uint32_t> usedHeadPartTypes;
        if (usedParts & ESM4::Armor::TES5_Hair)
            usedHeadPartTypes.insert(ESM4::HeadPart::Type_Hair);
        insertHeadParts(traits.mHeadParts, usedHeadPartTypes);
        insertHeadParts(isFemale ? race->mHeadPartIdsFemale : race->mHeadPartIdsMale, usedHeadPartTypes);
    }

    ESM4CreatureAnimation::ESM4CreatureAnimation(const MWWorld::Ptr& ptr, std::string_view model,
        osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem)
        : ESM4EquipmentAnimation(ptr, std::move(parentNode), resourceSystem)
    {
        mPtr.getRefData().setModelCollisionFlag(false);
        const VFS::Path::Normalized source(model);
        const VFS::Path::Normalized path = source.view().starts_with("meshes/")
            ? source
            : Misc::ResourceHelpers::correctMeshPath(source);
        setObjectRoot(path.value(), true, false, true);
        const auto file = mResourceSystem->getNifFileManager()->get(path);
        const auto* root = file->mRoots.empty() ? nullptr : dynamic_cast<const Nif::NiAVObject*>(file->mRoots.front());
        mPtr.getRefData().setModelCollisionFlag(Oblivion::creatureHasFatigueCollision(root));
        if (mPtr.getCellRef().getRagdollPose() == nullptr)
            addAnimDirectory(path.parent());
        const ESM4::Creature* creature = mPtr.get<ESM4::Creature>()->mBase;
        Resource::SceneManager* sceneManager = mResourceSystem->getSceneManager();
        for (const std::string& partModel : creature->mNif)
        {
            try
            {
                const VFS::Path::Normalized partPath = path.parent() / VFS::Path::Normalized(partModel);
                osg::ref_ptr<const osg::Node> node = sceneManager->getTemplate(partPath);
                const auto partFile = mResourceSystem->getNifFileManager()->get(partPath);
                osg::ref_ptr<osg::Node> attached
                    = attachOblivionCreaturePart(*partFile, std::move(node), *sceneManager, *mObjectRoot);
                mParts.emplace_back(std::make_unique<PartHolder>(std::move(attached)));
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Unable to attach ESM4 creature part " << partModel << " below "
                                    << path.parent() << ": " << e.what();
            }
        }
        const std::size_t ragdollBones = applyRagdollPose();
        Log(Debug::Info) << "M11 creature assembled: ref=" << mPtr.getCellRef().getRefId() << " model=" << path
                         << " parts=" << mParts.size() << " animation_groups=" << mSupportedAnimations.size()
                         << " ragdoll_bones=" << ragdollBones
                         << " fatigue_eligible=" << mPtr.getRefData().getModelCollisionFlag();
    }

    std::size_t ESM4CreatureAnimation::applyRagdollPose()
    {
        if (hasPhysicalPose())
            return 0;
        return applyTes4Ragdoll(mPtr.getCellRef().getRagdollPose(), getNodeMap(), mObjectRoot);
    }

    osg::Vec3f ESM4CreatureAnimation::runAnimation(float timepassed)
    {
        const osg::Vec3f movement = Animation::runAnimation(timepassed);
        applyRagdollPose();
        return movement;
    }
}

namespace MWRender
{
    void Objects::insertCreature4(const MWWorld::Ptr& ptr, const std::string& model)
    {
        insertBegin(ptr);
        ptr.getRefData().getBaseNode()->setNodeMask(Mask_Actor);
        osg::ref_ptr<ESM4CreatureAnimation> animation(new ESM4CreatureAnimation(
            ptr, model, osg::ref_ptr<osg::Group>(ptr.getRefData().getBaseNode()), mResourceSystem));
        mObjects.emplace(ptr.mRef, std::move(animation));
    }
}

namespace Oblivion
{
    void configureObjects(MWRender::Objects& objects)
    {
        configurePlayerRig(objects);
        objects.setNpcFactory([](const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> node,
                                  Resource::ResourceSystem* resources) -> osg::ref_ptr<MWRender::Animation> {
            return new MWRender::OblivionNpcAnimation(ptr, std::move(node), resources);
        });
    }
}
