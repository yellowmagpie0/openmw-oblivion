#ifndef OBLIVION_SCENE_NPCANIMATION_H
#define OBLIVION_SCENE_NPCANIMATION_H

#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include "tes4facegen.hpp"
#include <games/oblivion/scene/attachments.hpp>
#include "obliviondropplacement.hpp"

#include <cstdint>
#include <vector>

#include <osg/Geometry>

namespace ESM4
{
    struct EffectShader;
    struct Npc;
    struct Race;
}

namespace MWWorld
{
    class World;
    struct OblivionPackageSeat;
}

namespace MWRender
{
    // Shared native carried-weapon identity, attachment and drop preparation.
    // NPC body/face assembly and Creature body assembly remain separate.
    class ESM4EquipmentAnimation : public Animation, public MWWorld::InventoryStoreListener
    {
    public:
        struct CarriedWeaponPose
        {
            MWWorld::ConstPtr mItem;
            VFS::Path::Normalized mModel;
            // Binary file identity from the template actually instantiated.
            std::string mSourceHash;
            OblivionAttachedWeaponPose mScene;
            std::weak_ptr<const char> mBindingIdentity;
        };
        std::optional<CarriedWeaponPose> captureCarriedWeaponPose(const MWWorld::ConstPtr& item) const;
        bool isCurrentCarriedWeaponPose(const CarriedWeaponPose& pose) const noexcept;

        struct CarriedShieldPose
        {
            CarriedWeaponPose mAttachment;
            // Native process index7: independent of the mesh's Prn parent.
            OblivionAttachedWeaponPose mDropAnchor;
        };
        std::optional<CarriedShieldPose> captureCarriedShieldPose(const MWWorld::ConstPtr& item) const;
        bool isCurrentCarriedShieldPose(const CarriedShieldPose& pose) const noexcept;

        struct CarriedWeaponBody
        {
            CarriedWeaponPose mPose;
            std::shared_ptr<const NifBullet::ActorRagdollDefinition> mDefinition;
        };
        // Fallible, read-only preparation. Geometry must come from the same
        // bytes as the rendered attachment, even across independent caches.
        // This does not compute a dropped reference pose or publish a body.
        std::optional<CarriedWeaponBody> captureCarriedWeaponBody(const MWWorld::ConstPtr& item) const;
        bool isCurrentCarriedWeaponBody(const CarriedWeaponBody& body) const noexcept;

        struct CarriedWeaponDrop
        {
            CarriedWeaponBody mBody;
            OblivionDroppedWeaponPose mAnchor;
            std::shared_ptr<const NifBullet::ActorRagdollDefinition> mReferenceDefinition;
        };
        // The original NPC break path uses skeleton Weapon, not the model's
        // authored root. Caller resolves and guards the native actor placement.
        std::optional<CarriedWeaponDrop> captureCarriedWeaponDrop(
            const MWWorld::ConstPtr& item, const Nif::NiTransform& placement) const;
        bool isCurrentCarriedWeaponDrop(
            const CarriedWeaponDrop& drop, const Nif::NiTransform& placement) const noexcept;
        std::optional<CarriedWeaponDrop> captureCarriedWeaponDrop(
            const MWWorld::ConstPtr& item, const MWWorld::ESMStore& store) const;
        bool isCurrentCarriedWeaponDrop(
            const CarriedWeaponDrop& drop, const MWWorld::ESMStore& store) const noexcept;


        void equipmentChanged() override;
        virtual void refreshEquipment();
        void showWeapons(bool showWeapon) override;
        void attachArrow() override;
        void detachArrow() override;

    protected:
        ESM4EquipmentAnimation(const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode,
            Resource::ResourceSystem* resourceSystem);
        osg::ref_ptr<osg::Node> insertPart(
            std::string_view model, std::string_view attachBone = {}, std::string_view texture = {},
            bool correctHeadPartOrientation = true, std::vector<PartHolderPtr>* parts = nullptr,
            std::string* sourceHash = nullptr);
        void updateWeapon();
        void updateWeaponParts();
        std::vector<PartHolderPtr> mParts;
        // Carried objects have their own lifetime: sheathing must not detach
        // the actor's body or invalidate the face morph geometry.
        std::vector<PartHolderPtr> mWeaponParts;
        MWWorld::ConstPtr mCarriedWeapon;
        VFS::Path::Normalized mCarriedWeaponModel;
        std::string mCarriedWeaponRecordModel;
        std::string mCarriedWeaponSourceHash;
        std::shared_ptr<const char> mWeaponBindingIdentity;
        MWWorld::ConstPtr mCarriedShield;
        osg::ref_ptr<osg::Node> mCarriedShieldNode;
        osg::ref_ptr<osg::Node> mShieldDropAnchor;
        VFS::Path::Normalized mCarriedShieldModel;
        std::string mCarriedShieldRecordModel;
        std::string mCarriedShieldSourceHash;
        std::shared_ptr<const char> mShieldBindingIdentity;
        std::weak_ptr<const char> mCarriedShieldStorageIdentity;
        bool mShowWeapon = false;
    };

    class OblivionActorShader;

    class OblivionNpcAnimation : public ESM4EquipmentAnimation
    {
    public:
        OblivionNpcAnimation(const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode,
            Resource::ResourceSystem* resourceSystem);
        osg::Vec3f runAnimation(float timepassed) override;
        bool beginStandingDialogue();
        // The sleeper's occupied furniture marker chooses the feeder's
        // animation. Its track plays on the player, not on the sleeper.
        std::string_view vampireFeedGroup() const;
        void alignFeedingPlayer(MWWorld::World& world) const;
        static std::optional<float> vampireFeedProgress(const MWWorld::World& world);
        void lightDialoguePortrait();
        void endDialoguePresentation();
        void updateFace(float duration, int reaction = 0);
        void refreshEquipment() override;

    private:
        friend class MWWorld::World;
        std::shared_ptr<MWWorld::OblivionPackageSeat> mPackageSeat;
        ESM::FormKey mUnsupportedPackageSeat;
        float mPackageSeatRetry = 0.f;
        std::size_t applyRagdollPose();
        void insertHeadParts(const std::vector<ESM::FormId>& partIds, std::set<uint32_t>& usedHeadPartTypes);
        void updateParts();
        void updatePartsTES4(const ESM4::Npc& traits);
        void updatePartsTES5(const ESM4::Npc& traits);
        std::vector<Tes4FaceMorph> mFaceMorphs;
        std::shared_ptr<OblivionActorShader> mVisualAbility;
        const ESM4::EffectShader* mVisualAbilityShader = nullptr;
        bool mDialogueIdle = false;
        osg::ref_ptr<osg::Uniform> mDialogueAmbient;
        bool mRestoreDialogueWeapon = false;
        float mFaceAnimationTime = 0.f;
        VFS::Path::Normalized mVoiceFile;
        bool mHasLipCompanion = false;
    };

    /// Animation adapter for native ESM4 creatures. Oblivion stores one group
    /// per KF alongside the creature skeleton rather than in skeleton.kf.
    class ESM4CreatureAnimation : public ESM4EquipmentAnimation
    {
    public:
        ESM4CreatureAnimation(const MWWorld::Ptr& ptr, std::string_view model,
            osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem);
        osg::Vec3f runAnimation(float timepassed) override;

    private:
        std::size_t applyRagdollPose();
    };
}

#endif // OBLIVION_SCENE_NPCANIMATION_H
