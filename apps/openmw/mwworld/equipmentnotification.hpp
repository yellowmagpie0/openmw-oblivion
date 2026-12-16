#pragma once

namespace MWWorld
{
    // Destruction cancels an uncommitted event. Publication cannot invoke
    // observers while the inventory transaction is still being applied.
    struct EquipmentNotification
    {
        virtual ~EquipmentNotification() = default;
        virtual bool commit() noexcept = 0;
    };
}
