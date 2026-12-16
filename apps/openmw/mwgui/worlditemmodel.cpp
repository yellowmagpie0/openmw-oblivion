#include "worlditemmodel.hpp"
#include "../mwworld/playeractions.hpp"
#include "../mwworld/worldimp.hpp"

namespace MWGui
{
    std::optional<MWWorld::Ptr> WorldItemModel::tryMoveInventoryItem(
        const MWWorld::Ptr& actor, const ItemStack& item, size_t count)
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
        if (world && world->playerActions())
            return world->playerActions()->mDrop(*world, actor, item.mBase, count, mCursorX, mCursorY);
        return std::nullopt;
    }
}
