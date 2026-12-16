#ifndef OPENMW_EQUIPMENTNOTIFICATIONS_H
#define OPENMW_EQUIPMENTNOTIFICATIONS_H

#include <list>

#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWWorld
{
    struct World::OblivionEquipmentNotifications
    {
        std::shared_ptr<const char> mIdentity = std::make_shared<const char>();
        std::list<std::function<void()>> mPending;
        bool mDispatching = false;
        // Payload destructors can inspect retained preparations. Invalidate
        // their queue before destroying the list, including World teardown.
        ~OblivionEquipmentNotifications() { mIdentity.reset(); }
    };
}

#endif
