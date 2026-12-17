#include <components/esm4/weapontype.hpp>
#include <games/oblivion/scene/attachments.hpp>
#include "heldarrow.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwrender/util.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>

#include <cmath>

namespace Oblivion
{
    bool attachHeldArrow(MWRender::Animation& animation)
    {
        const auto actor = animation.getPtr();
        auto* resources = animation.animationResources();
        const auto* world = MWBase::Environment::get().getWorld().operator MWBase::World*();
        if (!world || world->getGameProfile() != ESM::GameProfile::Oblivion
            || actor.isEmpty() || !actor.getClass().hasInventoryStore(actor) || !resources)
            return false;
        if (!animation.getNode("ArrowBone"))
            return false;
        const auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto bow = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto ammo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
        if (bow == inventory.end() || ammo == inventory.end()
            || bow->getCellRef().getCount() <= 0 || ammo->getCellRef().getCount() <= 0)
            return false;
        const auto& store = world->getStore();
        const auto bowId = MWWorld::OblivionProfileServices::nativeItemId(store, bow->getCellRef().getRefId());
        const auto ammoId = MWWorld::OblivionProfileServices::nativeItemId(store, ammo->getCellRef().getRefId());
        const auto* weapon = store.get<ESM4::Weapon>().search(bowId);
        const auto* arrow = store.get<ESM4::Ammunition>().search(ammoId);
        if (!weapon || weapon->mData.type != ESM4::WeaponType::Bow || !arrow || arrow->mModel.empty())
            return false;
        const auto path = Misc::ResourceHelpers::correctMeshPath(arrow->mModel.getNormalized());
        auto* scene = resources->getSceneManager();
        const auto model = scene->getTemplate(path);
        auto geometry = MWRender::cloneOblivionArrowGeometry(*model, *scene);
        if (!geometry)
            return false;
        return animation.bindHeldProjectile("ArrowBone", geometry);
    }

    std::optional<osg::Vec3f> heldArrowPosition(MWRender::Animation& animation)
    {
        const auto actor = animation.getPtr();
        if (!animation.heldProjectile() || actor.isEmpty()) return {};
        auto* placement = actor.getRefData().getBaseNode();
        if (!placement) return {};
        // The renderer has several camera/shadow paths above the actor. The
        // actor placement owns the physical pose; require an unambiguous path
        // only between that placement and the attached arrow.
        const auto pose = MWRender::OblivionAttachedWeaponPose::capture(*placement, *animation.heldProjectile());
        if (!pose) return {};
        const auto position = pose->getWorldMatrix().getTrans();
        if (!std::isfinite(position.x()) || !std::isfinite(position.y()) || !std::isfinite(position.z())) return {};
        return position;
    }
}
