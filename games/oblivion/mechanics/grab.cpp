#include "grab.hpp"

#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/playerstate.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/raycasting.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>

#include <algorithm>
#include <cmath>

namespace Oblivion
{
    namespace
    {
        using namespace MWWorld;

        bool available(const Ptr& object, const Ptr& player)
        {
            return !object.isEmpty() && object.isInCell() && object.getRefData().getBaseNode()
                && object.getRefData().isEnabled() && !object.getBase()->isDeleted()
                && object.getCellRef().getCount() > 0 && object.getClass().isItem(object)
                && (object.getCell() == player.getCell()
                    || (object.getCell()->isExterior() && player.getCell()->isExterior()
                        && object.getCell()->getCell()->getWorldSpace() == player.getCell()->getCell()->getWorldSpace()));
        }

        void putDown(World& world, const Ptr& item)
        {
            // Native clutter does not have a shared rigid-body simulation.
            // Settle onto the nearest supporting surface, ignoring the object
            // itself and the player, without moving through a table or shelf.
            const auto from = item.getRefData().getPosition().asVec3();
            MWPhysics::RayCastingResult floor;
            if (world.castRenderingRay(floor, from, from - osg::Vec3f(0, 0, 4096), true, true, false, { &item, 1 }))
            {
                const auto bounds = world.getRenderingManager()->getCullSafeBoundingBox(item);
                const float height = bounds.valid() ? from.z() - bounds.zMin() : 0.f;
                world.moveObject(item, floor.mHitPos + osg::Vec3f(0, 0, height + .5f));
            }
        }
    }

    void updateGrab(MWWorld::World& world, float duration)
    {
        auto& session = playerState(world.getPlayer());
        const bool pressed = session.consumeGrabRequest();
        auto& held = session.heldObject();
        if (!pressed && !held)
            return;
        const auto player = world.getPlayerPtr();
        if (!player.isInCell())
        {
            held.reset();
            return;
        }
        const auto& environment = MWBase::Environment::get();
        const auto model = environment.getWorldModel();
        const auto input = environment.getInputManager();
        const auto* camera = world.getRenderingManager()->getCamera();
        const osg::Vec3f direction = camera->getOrient() * osg::Vec3f(0, 1, 0);
        const osg::Vec3f eye = osg::Vec3f(camera->getPosition()) + direction * camera->getCameraDistance();
        const float reach = world.getMaxActivationDistance();
        const bool grabbing = input->actionIsActive(MWInput::A_Grab) && input->getControlSwitch("playercontrols")
            && !environment.getWindowManager()->isGuiMode() && !player.getClass().getCreatureStats(player).isDead();
        if (pressed && grabbing && !held)
        {
            const auto item = world.getFocusObject();
            const float distance = world.getDistanceToFocusObject();
            if (!available(item, player) || distance < 0 || distance > reach)
                return;
            const auto id = OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
            const auto definition = OblivionProfileServices::itemDefinition(world.getStore(), id, &world);
            if (!definition)
                return;
            // Keep the picked point under the cursor even on long weapons.
            const auto offset = item.getRefData().getPosition().asVec3() - (eye + direction * distance);
            model->registerPtr(item);
            held = HeldObject{ item.getCellRef().getRefNum(), offset, std::min(distance, 96.f) };
            recordOblivionGrab(world, item, definition->mValue);
        }
        if (!held)
            return;
        const auto item = model->getPtr(held->mReference);
        if (!available(item, player))
        {
            held.reset();
            return;
        }
        const auto from = item.getRefData().getPosition().asVec3();
        if (!grabbing || (from - eye - held->mOffset).length() > reach + 64.f)
        {
            held.reset();
            putDown(world, item);
            return;
        }
        // Smooth the initial lift and sweep the path so a fast camera turn
        // cannot drag an object through the far side of a door.
        const auto target = eye + direction * held->mDistance + held->mOffset;
        auto next = from + (target - from) * (1.f - std::exp(-18.f * duration));
        if ((next - from).length2() < .0001f)
            return;
        MWPhysics::RayCastingResult obstruction;
        if (world.castRenderingRay(obstruction, from, next, true, false, false, { &item, 1 }))
            next = obstruction.mHitPos + obstruction.mHitNormal * 2.f;
        world.moveObject(item, next);
    }
}
