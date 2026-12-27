#pragma once

#include "runtimestate.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace ESM4
{
    // A player can be in only one private cell at a time. Store the timer
    // with the cell key and the warning count with the current speaker, in
    // the same saved player ledger as the incident counters. A load is not
    // a new entry into the room.
    class TrespassVisit
    {
        static constexpr std::string_view sPrefix = "trespass.";
        static constexpr std::string_view sRoom = "trespass.room.";
        static constexpr std::string_view sSpeaker = "trespass.speaker.";
        decltype(RuntimePlayerState::mActorValues)& mValues;

        auto find(std::string_view prefix) const
        {
            const auto it = mValues.lower_bound(prefix);
            return it != mValues.end() && it->first.starts_with(prefix) ? it : mValues.end();
        }

    public:
        static constexpr int sEscalated = 3;

        explicit TrespassVisit(RuntimePlayerState& player)
            : mValues(player.mActorValues)
        {
        }

        void leave()
        {
            auto it = mValues.lower_bound(sPrefix);
            while (it != mValues.end() && it->first.starts_with(sPrefix))
                it = mValues.erase(it);
        }

        void enter(const ESM::FormKey& room)
        {
            auto key = std::string(sRoom) + room.serialize();
            if (!mValues.contains(key))
            {
                leave();
                mValues.emplace(std::move(key), 0.);
            }
        }

        float timer() const
        {
            const auto it = find(sRoom);
            return it == mValues.end() ? 0.f
                : static_cast<float>(std::clamp(it->second, 0., double(std::numeric_limits<float>::max())));
        }

        void setTimer(float value)
        {
            if (const auto it = find(sRoom); it != mValues.end())
                it->second = value;
        }

        int count() const
        {
            const auto it = find(sSpeaker);
            return it == mValues.end() ? 0 : static_cast<int>(std::clamp(it->second, 0., double(sEscalated)));
        }

        int warningLevel(const ESM::FormKey& speaker) const
        {
            const auto it = find(sSpeaker);
            if (it == mValues.end() || it->second >= sEscalated || it->first != std::string(sSpeaker) + speaker.serialize())
                return -1;
            return count();
        }

        void setSpeaker(const ESM::FormKey& speaker, int level)
        {
            if (const auto it = find(sSpeaker); it != mValues.end())
                mValues.erase(it);
            mValues.emplace(std::string(sSpeaker) + speaker.serialize(), level);
        }
    };
}
