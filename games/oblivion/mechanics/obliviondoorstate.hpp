#ifndef OPENMW_MWMECHANICS_OBLIVIONDOORSTATE_H
#define OPENMW_MWMECHANICS_OBLIVIONDOORSTATE_H

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>
#include <unordered_map>

#include <components/esm/refid.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <apps/openmw/mwworld/doorstate.hpp>

namespace MWMechanics
{
    struct OblivionDoorRegion
    {
        std::vector<std::size_t> mIncomingWalk, mOutgoingWalk;
        std::vector<std::size_t> mIncomingDoors, mOutgoingDoors;
        std::vector<std::size_t> mDoorLandings;
    };

    // An optimistic search can reject disconnected destinations without looking
    // up every door in the destination's component. Never assume the reverse
    // edge exists. The real route still needs the actor's current permissions.
    inline bool oblivionRegionReachable(
        std::span<const OblivionDoorRegion> regions, std::size_t start, std::size_t goal)
    {
        std::vector<bool> visited(regions.size());
        std::vector<std::size_t> pending{ start };
        visited[start] = true;
        while (!pending.empty())
        {
            const auto region = pending.back();
            pending.pop_back();
            if (region == goal)
                return true;
            for (const auto* edges : { &regions[region].mDoorLandings, &regions[region].mOutgoingWalk })
                for (const auto next : *edges)
                    if (!visited[next])
                    {
                        visited[next] = true;
                        pending.push_back(next);
                    }
        }
        return false;
    }

    // Memoize locations, never values or borrowed pointers. Validate each hit
    // against the current unique-key snapshot so vector edits and world swaps
    // cannot return another reference's state. Missing keys are not cached.
    class OblivionSavedReferenceLookup
    {
        std::unordered_map<ESM::FormKey, std::size_t> mOffsets;

    public:
        const ESM4::RuntimeReferenceState* find(
            std::span<const ESM4::RuntimeReferenceState> references, const ESM::FormKey& key)
        {
            if (mOffsets.size() > references.size()) mOffsets.clear();
            if (const auto cached = mOffsets.find(key); cached != mOffsets.end()
                && cached->second < references.size() && references[cached->second].mKey == key)
                return &references[cached->second];
            const auto found = std::find_if(references.begin(), references.end(),
                [&](const auto& reference) { return reference.mKey == key; });
            if (found == references.end()) return nullptr;
            mOffsets.insert_or_assign(key, static_cast<std::size_t>(found - references.begin()));
            return &*found;
        }
    };

    // A read-only view of the current reference identities.
    // Index identities, not values: in-place state edits remain authoritative.
    // Only a known single append can extend the view. Other edits to the
    // vector or its keys require a new view.
    class OblivionSavedReferenceIndex
    {
        std::span<const ESM4::RuntimeReferenceState> mSource;
        std::span<const ESM4::RuntimeReferenceState> mSortedPrefix;
        std::vector<const ESM4::RuntimeReferenceState*> mTail;
        mutable std::optional<std::unordered_map<ESM::FormKey, const ESM4::RuntimeReferenceState*>> mLookups;

    public:
        explicit OblivionSavedReferenceIndex(std::span<const ESM4::RuntimeReferenceState> references)
            : mSource(references)
        {
            // A captured save is in key order. Low-process door and item changes
            // can append a few references to it between captures.
            const auto tail = std::is_sorted_until(references.begin(), references.end(),
                [](const auto& left, const auto& right) { return left.mKey < right.mKey; });
            mSortedPrefix = references.first(static_cast<std::size_t>(tail - references.begin()));
            mTail.reserve(references.size() - mSortedPrefix.size());
            for (auto it = tail; it != references.end(); ++it)
                mTail.push_back(&*it);
            const auto less = [](const auto* left, const auto* right) { return left->mKey < right->mKey; };
            std::stable_sort(mTail.begin(), mTail.end(), less);
        }

        bool matches(std::span<const ESM4::RuntimeReferenceState> references) const
        {
            return references.data() == mSource.data() && references.size() == mSource.size();
        }

        void cacheLookups() { mLookups.emplace(); }

        template <class Visitor>
        void forEachDynamic(Visitor visit) const
        {
            const auto first = std::partition_point(mSortedPrefix.begin(), mSortedPrefix.end(),
                [](const auto& reference) { return !reference.mKey.isDynamic(); });
            std::for_each(first, mSortedPrefix.end(), visit);
            for (const auto& reference : mSource.subspan(mSortedPrefix.size()))
                if (reference.mKey.isDynamic()) visit(reference);
        }

        // Called by the package door writer immediately after push_back.
        // Never infer that an unrelated size change was an append.
        void afterAppend(std::span<const ESM4::RuntimeReferenceState> references)
        {
            if (references.data() != mSource.data() || references.size() != mSource.size() + 1)
            {
                const bool cached = mLookups.has_value();
                *this = OblivionSavedReferenceIndex(references);
                if (cached) cacheLookups();
                return;
            }
            const auto& item = references.back();
            if (mLookups) mLookups->erase(item.mKey);
            if (mTail.empty() && (mSortedPrefix.empty() || !(item.mKey < mSortedPrefix.back().mKey)))
                mSortedPrefix = references;
            else
            {
                const auto pos = std::upper_bound(mTail.begin(), mTail.end(), item.mKey,
                    [](const ESM::FormKey& key, const auto* other) { return key < other->mKey; });
                mTail.insert(pos, &item);
            }
            mSource = references;
        }

        const ESM4::RuntimeReferenceState* find(const ESM::FormKey& key) const
        {
            if (!mLookups) return findOrdered(key);
            const auto [entry, inserted] = mLookups->try_emplace(key, nullptr);
            if (inserted) entry->second = findOrdered(key);
            return entry->second;
        }

    private:
        const ESM4::RuntimeReferenceState* findOrdered(const ESM::FormKey& key) const
        {
            const auto saved = std::lower_bound(mSortedPrefix.begin(), mSortedPrefix.end(), key,
                [](const auto& reference, const auto& wanted) { return reference.mKey < wanted; });
            if (saved != mSortedPrefix.end() && saved->mKey == key)
                return &*saved;
            const auto found = std::lower_bound(mTail.begin(), mTail.end(), key,
                [](const auto* reference, const ESM::FormKey& wanted) { return reference->mKey < wanted; });
            return found != mTail.end() && (*found)->mKey == key ? *found : nullptr;
        }
    };

    inline bool isOblivionDoorInterruption(const ESM4::RuntimeActorAiState& state)
    {
        return state.mPhase == ESM4::PackagePhase::Interrupted && !state.mDoor.isNull()
            && (state.mInterruptionReason == "door-unavailable" || state.mInterruptionReason == "door-locked");
    }

    struct OblivionDoorState
    {
        bool mAvailable = true;
        bool mLocked = false;
        ESM::RefId mKey;
        ESM::FormKey mOwner;
        bool mOpen = false;
    };

    // Resident state is authoritative, then a complete saved reference
    // snapshot, then authored data. In particular, false is a value, not an
    // instruction to fall back to a plugin's enabled/locked/owned state.
    inline OblivionDoorState resolveOblivionDoorState(OblivionDoorState authored,
        const ESM4::RuntimeReferenceState* saved, const std::optional<OblivionDoorState>& resident)
    {
        if (resident)
            return *resident;
        if (saved != nullptr)
        {
            if (const auto it = saved->mCustomState.find("obscript.door_default_open"); it != saved->mCustomState.end())
                if (const auto* open = std::get_if<bool>(&it->second))
                    authored.mOpen = *open;

            authored.mAvailable = saved->mEnabled && !saved->mDeleted;
            authored.mLocked = saved->mLockLevel > 0;
            if (const auto locked = saved->mCustomState.find("locked"); locked != saved->mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&locked->second);
                if (value == nullptr)
                    throw std::runtime_error("TES4 saved door locked state is not boolean");
                authored.mLocked = *value;
            }
            authored.mOwner = saved->mOwner.value_or(ESM::FormKey{});
            if (const auto group = saved->mCustomState.find("obscript.animation_group");
                group != saved->mCustomState.end())
            {
                // A saved pose overrides ONAM, including an explicit close.
                // Absolute animation clocks require a resident model to resolve.
                const auto* name = std::get_if<std::string>(&group->second);
                const auto progress = saved->mCustomState.find("obscript.animation_progress");
                const auto absolute = saved->mCustomState.find("obscript.animation_absolute");
                const auto* time = progress == saved->mCustomState.end()
                    ? nullptr : std::get_if<double>(&progress->second);
                const auto* isAbsolute = absolute == saved->mCustomState.end()
                    ? nullptr : std::get_if<bool>(&absolute->second);
                authored.mOpen = name && *name == "open" && time && *time >= 1.0
                    && (!isAbsolute || !*isAbsolute);
            }
        }
        return authored;
    }

    namespace ScriptDoor
    {
        enum State { Unknown, Open, Opening, Closed, Closing };

        constexpr bool needsTransition(std::int64_t requested, int current)
        {
            return requested == 0 ? current != Closed && current != Closing : current != Open && current != Opening;
        }
    }

    inline int oblivionDoorOpenState(MWWorld::DoorState state, float currentYaw, float closedYaw)
    {
        switch (state)
        {
            case MWWorld::DoorState::Opening:
                return ScriptDoor::Opening;
            case MWWorld::DoorState::Closing:
                return ScriptDoor::Closing;
            case MWWorld::DoorState::Idle:
                return currentYaw == closedYaw ? ScriptDoor::Closed : ScriptDoor::Open;
        }
        return ScriptDoor::Unknown;
    }

    inline MWWorld::DoorState oblivionDoorTransition(std::int64_t state)
    {
        return state == 0 ? MWWorld::DoorState::Closing : MWWorld::DoorState::Opening;
    }

    inline bool observesOblivionPhysicalDoorTransition(const ESM4::RuntimeActorAiState& state,
        const ESM::FormKey& initiator, const ESM::FormKey& cell)
    {
        return state.mActor != initiator && state.mTier == ESM4::ProcessTier::High
            && !state.mPackage.isNull() && !cell.isNull() && state.mCell == cell;
    }
}

#endif
