#pragma once

#include "../mwworld/ptr.hpp"

#include <components/esm/formkey.hpp>
#include <components/esm4/physicalmotion.hpp>

#include <map>
#include <optional>

namespace MWPhysics
{
    // Main-thread borrow for one gather or publish pass. Workers keep only
    // copies of the pulses. A later pass must reacquire the current store.
    class KnockbackView
    {
        using Pulse = ESM4::TimedKnockbackState;
        using Store = std::map<ESM::FormKey, Pulse>;
        Store* mStore = nullptr;
        MWWorld::Ptr mPlayer;
        ESM::FormKey mPlayerKey;

        ESM::FormKey key(const MWWorld::Ptr& actor) const
        {
            return actor == mPlayer ? mPlayerKey : actor.getCellRef().getFormKey();
        }

    public:
        KnockbackView() = default;
        KnockbackView(Store& store, const MWWorld::Ptr& player, const ESM::FormKey& playerKey)
            : mStore(&store)
            , mPlayer(player)
            , mPlayerKey(playerKey)
        {
        }

        std::optional<Pulse> read(const MWWorld::Ptr& actor) const
        {
            if (!mStore || actor.isEmpty())
                return std::nullopt;
            const auto found = mStore->find(key(actor));
            return found == mStore->end() ? std::nullopt : std::optional(found->second);
        }

        void publish(const MWWorld::Ptr& actor, const Pulse& expected, const Pulse& updated) const
        {
            if (mStore && !actor.isEmpty())
                commit(*mStore, key(actor), expected, updated);
        }

        static bool commit(Store& store, const ESM::FormKey& actor, const Pulse& expected, const Pulse& updated)
        {
            const auto found = store.find(actor);
            if (found == store.end() || found->second != expected)
                return false;
            // Validate before publication without modifying either input.
            auto checked = updated;
            ESM4::advanceNativeKnockback(checked, 0);
            if (updated.mRemaining == 0 && updated.mAcceleration == std::array<float, 3>{})
                store.erase(found);
            else
                found->second = updated;
            return true;
        }
    };
}
