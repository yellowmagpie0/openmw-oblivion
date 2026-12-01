#ifndef OPENMW_MWWORLD_TRADEVALUE_H
#define OPENMW_MWWORLD_TRADEVALUE_H

#include "class.hpp"
#include "ptr.hpp"

namespace MWWorld
{
    inline int getEffectiveTradeValue(const ConstPtr& item, int count)
    {
        float price = static_cast<float>(item.getClass().getValue(item));
        if (item.getClass().hasItemHealth(item))
        {
            price *= item.getClass().getItemNormalizedHealth(item);
        }
        return static_cast<int>(price * count);
    }
}

#endif
