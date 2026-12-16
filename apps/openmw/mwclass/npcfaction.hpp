#pragma once

#include <optional>

namespace ESM { struct NPC; }
namespace MWMechanics { class NpcStats; }
namespace MWWorld { class ESMStore; }

namespace MWClass
{
    struct PreparedNpcFactionReputation
    {
        int mFactionModifier;
        int mLevelModifier;
        int mRank;
        int mLevel;

        void install(MWMechanics::NpcStats& stats) const;
    };

    void initializeNpcFactionReputation(const ESM::NPC* base, MWMechanics::NpcStats& stats);
    std::optional<PreparedNpcFactionReputation> prepareNpcFactionReputation(
        const ESM::NPC& base, MWMechanics::NpcStats& stats, const MWWorld::ESMStore& store);
}
