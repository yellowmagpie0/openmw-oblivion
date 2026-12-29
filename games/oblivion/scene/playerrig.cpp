#include "../world/enchanting.hpp"
#include <games/oblivion/rules/sequencegroup.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <games/oblivion/scene/attachments.hpp>
#include <games/oblivion/scene/heldarrow.hpp>
#include "rules.hpp"
#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/playerviews.hpp>
#include "tes4facegen.hpp"
#include "tes4hair.hpp"
#include <components/esm4/loadweap.hpp>
#include <components/esm4/weapontype.hpp>
#include <apps/openmw/mwrender/npcanimation.hpp>
#include "oblivionattachment.hpp"

#include <osg/MatrixTransform>
#include <osg/UserDataContainer>


#include <components/debug/debuglog.hpp>


#include <components/misc/resourcehelpers.hpp>

#include <components/esm3/loadrace.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadeyes.hpp>
#include <components/esm4/loadhair.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadgmst.hpp>
#include <games/oblivion/rules/firstpersonview.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>

#include <components/vfs/manager.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <apps/openmw/mwmechanics/actorutil.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include <apps/openmw/mwmechanics/weapontype.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwrender/actorutil.hpp>
#include <apps/openmw/mwrender/util.hpp>

namespace MWRender
{
    class NpcAnimation::RigAdapter final : public NpcRig
    {
        NpcAnimation& mView;
        std::vector<PartHolderPtr> mParts;
        std::vector<Tes4FaceMorph> mFaceMorphs;
        float mFaceAnimationTime = 0.f;
        osg::ref_ptr<osg::MatrixTransform> mFirstPersonRoot;
        float mFirstPersonHeight = 0.f;
        float mFirstPersonFollow = 1.f;

        void updateOblivionPlayerParts();
        void refreshOblivionPlayerParts();
        void removeOblivionFirstPersonRoot();
        void updateOblivionFirstPersonRoot(float elapsed);

    public:
        explicit RigAdapter(NpcAnimation& view) : mView(view)
        {
            mShieldBone = "Torch";
            mWeaponBone = "Weapon";
        }
        void clearParts() override
        {
            mParts.clear();
            mFaceMorphs.clear();
            mFaceAnimationTime = 0.f;
        }
        void releaseRoot() override { removeOblivionFirstPersonRoot(); }
        void mountRoot() override;
        void assemble() override { updateOblivionPlayerParts(); }
        void loadAnimations(std::string_view model) override
        {
            mView.addAnimDirectory(VFS::Path::Normalized(model).parent());
        }
        void preloadReactions() override { mView.getNativeReactionCatalog(); }
        void update(float elapsed) override
        {
            mFaceAnimationTime += elapsed;
            animateTes4FaceGen(mFaceMorphs, mFaceAnimationTime, false, false, 0.f, mFaceAnimationTime);
            mView.updateHeadTime(elapsed);
            updateOblivionFirstPersonRoot(elapsed);
        }
        void equipmentChanged() override;
        void preview(std::string& groupname, bool& showCarriedLeft) override;
        void bindPart(osg::Node& node, bool weapon) override
        {
            node.setUserValue("openmwNativeActorAttachment", true);
            if (weapon) hideOblivionWeaponScabbard(node);
        }
        void attachArrow() override { Oblivion::attachHeldArrow(mView); }
    };

    namespace
    {
        const ESM4::Npc* findOblivionPlayer(const MWWorld::ESMStore& store)
        {
            for (const ESM4::Npc& npc : store.get<ESM4::Npc>())
                if (Misc::StringUtils::ciEqual(npc.mEditorId, "Player"))
                    return &npc;
            return nullptr;
        }

        template <class Record>
        std::string_view oblivionEquipmentModel(const Record& record, bool female)
        {
            if (female && !record.mModelFemale.empty())
                return record.mModelFemale.getOriginal();
            if (!record.mModelMale.empty())
                return record.mModelMale.getOriginal();
            if (!record.mModelFemale.empty())
                return record.mModelFemale.getOriginal();
            return record.mModel.getOriginal();
        }

        std::string_view oblivionBodyMesh(std::size_t part, bool female)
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
    }

    void NpcAnimation::RigAdapter::updateOblivionPlayerParts()
    {
        if (mView.mObjectRoot == nullptr)
            return;
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const ESM4::Npc* player = findOblivionPlayer(store);
        if (player == nullptr)
            return;
        const auto& session = Oblivion::playerState(MWBase::Environment::get().getWorld()->getPlayer());
        const auto* appearance = mView.mViewMode == VM_HeadOnly ? session.preview() : nullptr;
        if (!appearance && session.appearance())
            appearance = &*session.appearance();
        std::optional<ESM4::Npc> customized;
        if (appearance)
        {
            auto& traits = customized.emplace(*player);
            const ESM::FormKeyResolver resolver(MWBase::Environment::get().getWorld()->getContentFiles());
            traits.mHair = resolver.toFormId(appearance->mHair).value_or(ESM::FormId{});
            traits.mEyes = resolver.toFormId(appearance->mEyes).value_or(ESM::FormId{});
            traits.mHairLength = appearance->mHairLength;
            const auto& rgb = appearance->mHairColour;
            traits.mHairColour = { rgb[0], rgb[1], rgb[2], 0 };
            traits.mSymShapeModeCoefficients.assign(appearance->mShape.begin(), appearance->mShape.end());
            traits.mAsymShapeModeCoefficients.assign(appearance->mAsymmetry.begin(), appearance->mAsymmetry.end());
            traits.mSymTextureModeCoefficients.assign(appearance->mTexture.begin(), appearance->mTexture.end());
            player = &traits;
        }
        const ESM::RefId selectedRace = mView.mNpc != nullptr ? mView.mNpc->mRace : ESM::RefId(player->mRace);
        const ESM4::Race* race = store.get<ESM4::Race>().search(selectedRace);
        if (race == nullptr)
            race = store.get<ESM4::Race>().search(ESM::RefId(player->mRace));
        if (race == nullptr)
            return;

        const bool female = mView.mNpc != nullptr ? !mView.mNpc->isMale()
                                           : (player->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0;
        std::uint32_t covered = 0;
        std::set<std::string, std::less<>> attachedModels;
        const auto attachPart = [&](std::string_view model, std::string_view bone, std::string_view texture = {},
                                    Tes4FaceGenPart faceGen = Tes4FaceGenPart::None,
                                    bool correctHeadPartOrientation = true) -> osg::ref_ptr<osg::Node> {
            if (model.empty())
                return {};
            const VFS::Path::Normalized path
                = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model));
            if (!attachedModels.emplace(path.value()).second)
                return {};
            try
            {
                osg::Quat headPartCorrection;
                const osg::Quat* attitude = nullptr;
                if (correctHeadPartOrientation && Misc::StringUtils::ciEqual(bone, "Bip01 Head"))
                {
                    const NodeMap& nodes = mView.getNodeMap();
                    const auto found = nodes.find(Misc::StringUtils::lowerCase(bone));
                    if (found != nodes.end() && found->second != nullptr)
                    {
                        const osg::MatrixList matrices = found->second->getWorldMatrices(mView.mObjectRoot);
                        if (!matrices.empty())
                        {
                            headPartCorrection = getTes4HeadPartCorrection(matrices.front());
                            attitude = &headPartCorrection;
                        }
                    }
                }
                osg::ref_ptr<osg::Node> node = bone.empty()
                    ? attachOblivionRigidPart(*mView.mResourceSystem, path, *mView.mObjectRoot)
                    : mView.attach(path, bone, {}, false, attitude);
                // Match native NPC parts: independently loaded geometry and
                // head-correction wrappers follow the rig, but are not its
                // physical nodes when the Player falls or gets up.
                node->setUserValue("openmwNativeActorAttachment", true);
                isolateTes4ActorGeometry(*node);
                filterOblivionBodyParts(*node, mView.mViewMode == VM_FirstPerson);
                if (!texture.empty())
                    overrideAllTextures(VFS::Path::Normalized(texture), mView.mResourceSystem, *node);
                if (faceGen == Tes4FaceGenPart::None && texture.empty())
                    applyTes4ClothingSkin(*node, *player, *race, female, *mView.mResourceSystem);
                if (faceGen != Tes4FaceGenPart::None)
                    applyTes4FaceGen(path.value(), *node, *player, *race, female, texture, faceGen,
                        mView.mResourceSystem, mFaceMorphs);
                mParts.emplace_back(std::make_unique<PartHolder>(node));
                return node;
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Unable to attach Oblivion player part " << path << ": " << e.what();
                return {};
            }
        };

        const bool portrait = mView.mViewMode == VM_HeadOnly;
        {
            const auto visibleInView = [&](std::uint32_t slots) {
                if (portrait)
                    return (slots & ESM4::Armor::TES4_UpperBody) != 0
                        && !(slots & (ESM4::Armor::TES4_Head | ESM4::Armor::TES4_Hair));
                return mView.mViewMode != VM_FirstPerson
                    || (slots & (ESM4::Armor::TES4_UpperBody | ESM4::Armor::TES4_Hands | ESM4::Armor::TES4_Shield)) != 0;
            };
            // The portrait prototype has no inventory. Show the current
            // shirt or cuirass fitted to the draft, leaving the face clear.
            const auto actor = portrait ? MWBase::Environment::get().getWorld()->getPlayerPtr() : mView.mPtr;
            MWWorld::InventoryStore& inventory = actor.getClass().getInventoryStore(actor);
            // A bow occupies the right inventory slot but the character
            // grips it with the left hand. The right hand pulls the string.
            mWeaponBone = "Weapon";
            const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (right != inventory.end())
            {
                const auto* weapon = store.get<ESM4::Weapon>().search(
                    MWWorld::equipmentBase(store, right->getCellRef().getRefId()));
                if (weapon && weapon->mData.type == ESM4::WeaponType::Bow && mView.getNode("Torch"))
                    mWeaponBone = "Torch";
            }
            for (auto iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
            {
                const MWWorld::Ptr item = *iterator;
                int equippedSlot = 0;
                while (equippedSlot < MWWorld::InventoryStore::Slots && inventory.getSlot(equippedSlot) != iterator)
                    ++equippedSlot;
                if (equippedSlot == MWWorld::InventoryStore::Slots)
                    continue;
                const ESM::RefId refId = MWWorld::equipmentBase(store, item.getCellRef().getRefId());
                const ESM::FormId* id = refId.getIf<ESM::FormId>();
                if (id == nullptr)
                    continue;
                if (const ESM4::Armor* armor = store.get<ESM4::Armor>().search(*id))
                {
                    const std::uint32_t slots = armor->mArmorFlags & 0xffffu;
                    if ((slots & ESM4::Armor::TES4_Shield) && MWMechanics::hasTwoHandedWeaponEquipped(inventory))
                        continue;
                    if (visibleInView(slots) && (slots == 0 || (slots & ~covered) != 0))
                    {
                        const auto bone = (slots & ESM4::Armor::TES4_Shield) ? std::string_view{}
                            : (slots & (ESM4::Armor::TES4_Head | ESM4::Armor::TES4_Hair)) ? "Bip01 Head" : "Bip01";
                        const auto node = attachPart(oblivionEquipmentModel(*armor, female), bone);
                        if (node)
                            node->setUserValue("openmwInventorySlot", equippedSlot);
                        if (node && (slots & ESM4::Armor::TES4_Shield))
                            Log(Debug::Info) << "M15 carried shield attached: ref=" << mView.mPtr.getCellRef().getRefId()
                                             << " view=" << (mView.mViewMode == VM_FirstPerson ? "first" : "third");
                        covered |= slots;
                    }
                }
                else if (const ESM4::Clothing* clothing = store.get<ESM4::Clothing>().search(*id))
                {
                    const std::uint32_t slots = clothing->mClothingFlags & 0xffffu;
                    if (visibleInView(slots) && (slots == 0 || (slots & ~covered) != 0))
                    {
                        const auto node = attachPart(oblivionEquipmentModel(*clothing, female),
                            slots & (ESM4::Armor::TES4_Head | ESM4::Armor::TES4_Hair) ? "Bip01 Head" : "Bip01");
                        if (node)
                            node->setUserValue("openmwInventorySlot", equippedSlot);
                        covered |= slots;
                    }
                }
            }

            static constexpr std::array<std::uint32_t, ESM4::Race::NumBodyParts> bodySlots = {
                ESM4::Armor::TES4_UpperBody, ESM4::Armor::TES4_LowerBody, ESM4::Armor::TES4_Hands,
                ESM4::Armor::TES4_Feet, ESM4::Armor::TES4_Tail
            };
            const auto& body = female ? race->mBodyPartsFemale : race->mBodyPartsMale;
            for (std::size_t i = 0; i < body.size() && i < bodySlots.size(); ++i)
            {
                if (portrait && i != ESM4::Race::UpperBody)
                    continue;
                if ((covered & bodySlots[i]) == 0 && (mView.mViewMode != VM_FirstPerson
                                                        || (bodySlots[i]
                                                            & (ESM4::Armor::TES4_UpperBody
                                                                | ESM4::Armor::TES4_Hands))))
                {
                    const std::string_view model
                        = body[i].mesh.empty() ? oblivionBodyMesh(i, female) : body[i].mesh;
                    attachPart(model, "Bip01", body[i].texture, Tes4FaceGenPart::Body);
                }
            }
        }

        if (mView.mViewMode != VM_FirstPerson && (covered & ESM4::Armor::TES4_Head) == 0)
        {
            const auto& head
                = female && !race->mHeadPartsFemale.empty() ? race->mHeadPartsFemale : race->mHeadParts;
            for (std::size_t i = 0; i < head.size(); ++i)
            {
                if ((i == ESM4::Race::EarMale && female) || (i == ESM4::Race::EarFemale && !female))
                    continue;
                std::string_view texture = head[i].texture;
                if ((i == ESM4::Race::EyeLeft || i == ESM4::Race::EyeRight) && !player->mEyes.isZeroOrUnset())
                    if (const ESM4::Eyes* eyes = store.get<ESM4::Eyes>().search(player->mEyes))
                        texture = eyes->mIcon;
                if (auto node = attachPart(head[i].mesh, "Bip01 Head", texture,
                        i == ESM4::Race::Head ? Tes4FaceGenPart::Head : Tes4FaceGenPart::Other,
                        shouldCorrectTes4HeadPartOrientation(i, head[i].mesh, *mView.mResourceSystem)))
                    configureTes4HeadPartLighting(*node, i);
            }
            const ESM::FormId hairId = !appearance && player->mHair.isZeroOrUnset()
                ? race->mDefaultHair[female ? 1 : 0] : player->mHair;
            if ((covered & ESM4::Armor::TES4_Hair) == 0 && !hairId.isZeroOrUnset())
                if (const ESM4::Hair* hair = store.get<ESM4::Hair>().search(hairId))
                    if (const osg::ref_ptr<osg::Node> node
                        = attachPart(hair->mModel.getOriginal(), "Bip01 Head", hair->mIcon, Tes4FaceGenPart::Other))
                    {
                        const osg::Vec4f color(player->mHairColour.red / 255.f, player->mHairColour.green / 255.f,
                            player->mHairColour.blue / 255.f, 1.f);
                        applyTes4HairTint(*node, color, *mView.mResourceSystem->getSceneManager());
                    }
        }

        Log(Debug::Info) << "M11 player assembled: sex=" << (female ? "female" : "male")
                         << " view=" << (portrait ? "portrait" : mView.mViewMode == VM_FirstPerson ? "first" : "third")
                         << " parts=" << mParts.size()
                         << " face_morph_meshes=" << mFaceMorphs.size() << " covered_slots=0x" << std::hex
                         << covered << std::dec << " animation_groups=" << mView.mSupportedAnimations.size();
    }

    void NpcAnimation::RigAdapter::removeOblivionFirstPersonRoot()
    {
        if (!mFirstPersonRoot)
            return;
        // Restore Animation's direct-child invariant before setObjectRoot or
        // base destruction removes the model. No wrapper survives a rebuild.
        mFirstPersonRoot->removeChild(mView.mObjectRoot);
        mView.mInsert->addChild(mView.mObjectRoot);
        mView.mInsert->removeChild(mFirstPersonRoot);
        mFirstPersonRoot = nullptr;
    }

    void NpcAnimation::RigAdapter::updateOblivionFirstPersonRoot(float elapsed)
    {
        if (!mFirstPersonRoot)
            return;
        auto& world = *MWBase::Environment::get().getWorld();
        ESM4::FirstPersonViewSettings settings;
        for (const auto& setting : MWBase::Environment::get().getESMStore()->get<ESM4::GameSetting>())
        {
            float* target = nullptr;
            if (Misc::StringUtils::ciEqual(setting.mEditorId, "fFirstPersonHandFollowMult"))
                target = &settings.mHandFollowMultiplier;
            else if (Misc::StringUtils::ciEqual(setting.mEditorId, "fFirstPersonScaleSeconds"))
                target = &settings.mScaleSeconds;
            if (target)
                if (const auto* value = std::get_if<float>(&setting.mData))
                    *target = *value;
        }
        const auto& position = mView.mPtr.getRefData().getPosition();
        ESM4::FirstPersonRootInput input;
        input.mPreviousFollow = mFirstPersonFollow;
        input.mElapsed = elapsed;
        input.mPitch = position.rot[0];
        input.mYaw = position.rot[2];
        input.mGroup1 = ESM4::SequenceGroup::firstPersonGroup(mView.getActiveAnimationGroup(BoneGroup_Torso));
        input.mGroup3 = ESM4::SequenceGroup::firstPersonGroup(mView.getActiveAnimationGroup(BoneGroup_RightArm));
        if (mView.mPtr == world.getPlayerPtr())
            input.mProcessAction = MWMechanics::oblivionProcessAction(world, mView.mPtr);
        const auto result = ESM4::updateFirstPersonRootRotation(input, settings);
        if (!result)
            return;
        const auto paths = mView.mInsert->getParentalNodePaths();
        osg::Matrix inverseParent;
        if (paths.empty() || !inverseParent.invert(osg::computeLocalToWorld(paths.front())))
            return;
        mFirstPersonFollow = result->mFollow;
        osg::Vec3f scale(std::abs(mView.mPtr.getCellRef().getScale()),
            std::abs(mView.mPtr.getCellRef().getScale()), std::abs(mView.mPtr.getCellRef().getScale()));
        // This root remains first-person even while the camera shows the body.
        // Its hand proportions depend on race height, never race weight or POV.
        const auto* race = MWBase::Environment::get().getESMStore()->get<ESM::Race>().find(mView.mNpc->mRace);
        scale *= mView.mNpc->isMale() ? race->mData.mMaleHeight : race->mData.mFemaleHeight;
        osg::Vec3d origin(position.pos[0], position.pos[1], position.pos[2] + mFirstPersonHeight);
        // Keep a relative transform so OSG retains the view matrix and actor
        // state inheritance. Cancel the existing actor placement before giving
        // this model its separate native world placement and unscaled eye offset.
        mFirstPersonRoot->setMatrix(
            osg::Matrix::translate(0., 0., -double(mFirstPersonHeight))
            * osg::Matrix::scale(scale) * osg::Matrix(result->mRotation.toMatrix())
            * osg::Matrix::translate(origin) * inverseParent);
    }

    void NpcAnimation::RigAdapter::refreshOblivionPlayerParts()
    {
        mParts.clear();
        mView.mNodeMap.clear();
        mView.mNodeMapCreated = false;
        mFaceMorphs.clear();
        updateOblivionPlayerParts();
        mView.refreshAnimationBindings();
    }

    void NpcAnimation::RigAdapter::mountRoot()
    {
        if (mView.mViewMode == VM_FirstPerson)
        {
            if (const osg::Node* camera = mView.getNode("Camera01"))
            {
                const auto paths = camera->getParentalNodePaths(mView.mObjectRoot.get());
                if (!paths.empty())
                {
                    // Cache camera height before animation moves the skeleton.
                    mFirstPersonHeight = osg::computeLocalToWorld(paths.front()).getTrans().z();
                    mFirstPersonRoot = new osg::MatrixTransform;
                    mFirstPersonRoot->setName("Oblivion first-person eye pivot");
                    mView.mInsert->removeChild(mView.mObjectRoot);
                    mFirstPersonRoot->addChild(mView.mObjectRoot);
                    mView.mInsert->addChild(mFirstPersonRoot);
                    updateOblivionFirstPersonRoot(0.f);
                    Log(Debug::Verbose) << "M15 first-person eye pivot: height=" << mFirstPersonHeight;
                }
            }
        }
    }

    void NpcAnimation::RigAdapter::equipmentChanged()
    {
        if (mView.mPtr == MWMechanics::getPlayer())
        {
            if (!mView.mPassivePlayback)
                MWWorld::Game::playerEquipmentChanged(*static_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld())));
            refreshOblivionPlayerParts();
        }
    }

    void NpcAnimation::RigAdapter::preview(std::string& groupname, bool& showCarriedLeft)
    {
        auto& inv = mView.mPtr.getClass().getInventoryStore(mView.mPtr);
        const auto iter = inv.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        refreshOblivionPlayerParts();
        groupname = mView.hasAnimation("handtohandidle") ? "handtohandidle" : "idle";
        if (iter != inv.end())
        {
            const auto& store = *MWBase::Environment::get().getESMStore();
            const auto* weapon = store.get<ESM4::Weapon>().search(
                MWWorld::equipmentBase(store, iter->getCellRef().getRefId()));
            // TES4 WEAP types distinguish staves from two-handed blunt weapons.
            constexpr std::array poses{ "onehandidle", "twohandidle", "onehandidle", "twohandidle",
                "staffidle", "bowidle" };
            if (weapon && weapon->mData.type < poses.size() && mView.hasAnimation(poses[weapon->mData.type]))
                groupname = poses[weapon->mData.type];
            showCarriedLeft = !MWMechanics::hasTwoHandedWeaponEquipped(inv);
        }
    }
}

namespace MWRender
{
    namespace
    {
        std::unique_ptr<NpcRig> createRig(NpcAnimation& view)
        {
            return std::make_unique<NpcAnimation::RigAdapter>(view);
        }

        void preparePlayerViews(PlayerViews& views, const MWWorld::Ptr& player, Resource::ResourceSystem* resources,
            float fieldOfView, bool first)
        {
            views.mBodyNode = new osg::Group;
            views.mBodyNode->setName("Player body view");
            views.mFirstPersonNode = new osg::Group;
            views.mFirstPersonNode->setName("Player first-person view");
            // Unpublished roots must not update or draw during resource loads.
            views.mBodyNode->setNodeMask(0); views.mFirstPersonNode->setNodeMask(0);
            views.mParent.addChild(views.mBodyNode);
            views.mParent.addChild(views.mFirstPersonNode);
            views.mBody = new NpcAnimation(player, views.mBodyNode, resources, false,
                NpcAnimation::VM_Normal, fieldOfView, false, createRig);
            views.mFirstPerson = new NpcAnimation(player, views.mFirstPersonNode, resources, true,
                NpcAnimation::VM_FirstPerson, fieldOfView, true, createRig);
            // Resolve the authored reaction inventories while these roots are
            // unpublished, rather than making the first contact load them.
            views.mBody->rig()->preloadReactions();
            views.mFirstPerson->rig()->preloadReactions();
            views.mBody->setPlaybackPeer(views.mFirstPerson);
            views.mBody->setPresentationVisible(!first); views.mFirstPerson->setPresentationVisible(first);
        }
    }
}

namespace Oblivion
{
    void configurePlayerRig(MWRender::Objects& objects)
    {
        objects.setRigFactory(MWRender::createRig, MWRender::preparePlayerViews);
    }
}
