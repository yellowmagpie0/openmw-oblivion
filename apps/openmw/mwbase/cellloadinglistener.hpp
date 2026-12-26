#pragma once

#include <components/loadinglistener/loadinglistener.hpp>

namespace MWWorld
{
    class Cell;
}

namespace MWBase
{
    // A transition knows its destination before the player changes cells.
    // Ordinary loading listeners (including background workers) need only progress.
    class CellLoadingListener : public Loading::Listener
    {
    public:
        virtual void setDestination(const MWWorld::Cell& cell) = 0;
    };
}
