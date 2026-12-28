#pragma once

#include "runtimestate.hpp"

#include <components/esm/defs.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm4/common.hpp>

#include <algorithm>
#include <set>
#include <string>

namespace ESM4
{
    // Only a plugin absent from the save can retire a saved placement. An
    // absent or inconsistent record must still go through normal validation.
    class PlacementChanges
    {
        const ESM::FormKeyIndex& mIndex;
        std::set<std::string, std::less<>> mSavedPlugins;

    public:
        PlacementChanges(const ESM::FormKeyIndex& index, const RuntimeState& state)
            : mIndex(index)
        {
            for (const auto& content : state.mContent)
                mSavedPlugins.insert(ESM::normalizePluginName(content.mPlugin));
        }

        const ESM::FormRecordMetadata* replacement(const ESM::FormKey& key) const
        {
            if (!key.isContent())
                return nullptr;
            const auto* winner = mIndex.winner(key);
            return winner && !mSavedPlugins.contains(winner->mWinningPlugin) ? winner : nullptr;
        }

        bool matchesSavedPlacement(const ESM::FormRecordMetadata& winner, const ESM::FormKey& base) const
        {
            const auto& history = *mIndex.history(winner.mKey);
            const auto previous = std::find_if(history.rbegin(), history.rend(), [&](const auto& entry) {
                return mSavedPlugins.contains(entry.mWinningPlugin);
            });
            if (previous == history.rend() || previous->mDeleted || previous->mRecordType != winner.mRecordType)
                return false;
            return std::ranges::any_of(previous->mReferences, [&](const auto& link) {
                return link.mSubRecordType == ESM::fourCC("NAME") && link.mTarget == base;
            });
        }

        bool deletedActor(const ESM::FormRecordMetadata& winner, const ESM::FormKey& base) const
        {
            return winner.mDeleted && (winner.mRecordType == REC_ACHR || winner.mRecordType == REC_ACRE)
                && matchesSavedPlacement(winner, base);
        }

        void discardDeletedActorAi(RuntimeState& state) const
        {
            // Distant NPCs and creatures can have AI even if the save never
            // needed a modified reference for them (e.g. Thieves Den).
            std::set<ESM::FormKey> removed;
            std::erase_if(state.mActorAi, [&](const auto& actor) {
                const auto* winner = replacement(actor.mActor);
                if (!winner || !deletedActor(*winner, actor.mBase))
                    return false;
                removed.insert(actor.mActor);
                return true;
            });
            if (removed.empty())
                return;
            std::erase_if(state.mDetectionVectors, [&](const auto& vector) {
                return removed.contains(vector.mObserver) || removed.contains(vector.mTarget);
            });
            std::erase_if(state.mPendingPackageDone, [&](const auto& event) { return removed.contains(event.mActor); });
        }
    };
}
