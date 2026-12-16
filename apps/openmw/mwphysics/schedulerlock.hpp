#ifndef OPENMW_MWPHYSICS_SCHEDULERLOCK_H
#define OPENMW_MWPHYSICS_SCHEDULERLOCK_H

#include "mtphysics.hpp"

#include <mutex>
#include <optional>
#include <shared_mutex>

namespace MWPhysics
{
    template <class Mutex>
    std::optional<std::unique_lock<Mutex>> makeExclusiveLock(Mutex& mutex, LockingPolicy lockingPolicy)
    {
        if (lockingPolicy == LockingPolicy::NoLocks)
            return {};
        return std::unique_lock(mutex);
    }

    /// @brief A scoped lock that is either exclusive or inexistent depending on configuration
    template <class Mutex>
    class MaybeExclusiveLock
    {
    public:
        /// @param mutex a mutex
        /// @param lockingPolicy determines whether locking is required
        explicit MaybeExclusiveLock(Mutex& mutex, LockingPolicy lockingPolicy)
            : mImpl(makeExclusiveLock(mutex, lockingPolicy))
        {
        }

    private:
        std::optional<std::unique_lock<Mutex>> mImpl;
    };

    template <class Mutex>
    std::optional<std::shared_lock<Mutex>> makeSharedLock(Mutex& mutex, LockingPolicy lockingPolicy)
    {
        if (lockingPolicy == LockingPolicy::NoLocks)
            return {};
        return std::shared_lock(mutex);
    }

    /// @brief A scoped lock that is either shared or inexistent depending on configuration
    template <class Mutex>
    class MaybeSharedLock
    {
    public:
        /// @param mutex a shared mutex
        /// @param lockingPolicy determines whether locking is required
        explicit MaybeSharedLock(Mutex& mutex, LockingPolicy lockingPolicy)
            : mImpl(makeSharedLock(mutex, lockingPolicy))
        {
        }

    private:
        std::optional<std::shared_lock<Mutex>> mImpl;
    };
}

#endif
