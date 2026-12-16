#include "npcfaction.hpp"

#include "../mwbase/environment.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwworld/esmstore.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace MWClass
{
    namespace
    {
        struct NpcFactionSettings
        {
            std::optional<int> mFaction;
            std::optional<int> mLevel;
        };

        NpcFactionSettings& npcFactionSettings()
        {
            static NpcFactionSettings settings;
            return settings;
        }

        int checkedNpcFactionReputation(int factionModifier, int levelModifier, int rank, int level)
        {
            const auto checked = [](std::int64_t value) {
                if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
                    throw std::runtime_error("Prepared NPC faction reputation arithmetic is out of range");
                return static_cast<int>(value);
            };
            // Validate each consumed integer operation, including products that
            // could cancel in the final sum. Widen before offsetting or multiplying.
            const int rankFactor = checked(std::int64_t(rank) + 1);
            const int levelFactor = checked(std::int64_t(level) - 1);
            const int faction = checked(std::int64_t(factionModifier) * rankFactor);
            const int levelReputation = checked(std::int64_t(levelModifier) * levelFactor);
            return checked(std::int64_t(faction) + levelReputation);
        }
    }

    void PreparedNpcFactionReputation::install(MWMechanics::NpcStats& stats) const
    {
        auto& settings = npcFactionSettings();
        const int reputation = checkedNpcFactionReputation(settings.mFaction.value_or(mFactionModifier),
            settings.mLevel.value_or(mLevelModifier), mRank, mLevel);
        // Preserve already initialized ordinary caches. Otherwise prime
        // them only at the original restoration phase, without a lookup.
        if (!settings.mFaction)
            settings.mFaction = mFactionModifier;
        if (!settings.mLevel)
            settings.mLevel = mLevelModifier;
        stats.setReputation(reputation);
    }

    void initializeNpcFactionReputation(const ESM::NPC* base, MWMechanics::NpcStats& stats)
    {
        if (base->mFaction.empty())
            return;
        auto& settings = npcFactionSettings();
        // Keep the ordinary first-use lookup order and partial cache state
        // when the second setting lookup fails.
        const auto& store = MWBase::Environment::get().getESMStore()->get<ESM::GameSetting>();
        if (!settings.mFaction)
            settings.mFaction = store.find("iAutoRepFacMod")->mValue.getInteger();
        if (!settings.mLevel)
            settings.mLevel = store.find("iAutoRepLevMod")->mValue.getInteger();
        stats.setReputation(*settings.mFaction * (base->getFactionRank() + 1)
            + *settings.mLevel * (stats.getLevel() - 1));
    }

    std::optional<PreparedNpcFactionReputation> prepareNpcFactionReputation(
        const ESM::NPC& base, MWMechanics::NpcStats& stats, const MWWorld::ESMStore& store)
    {
        if (base.mFaction.empty())
            return {};
        const auto& settings = npcFactionSettings();
        const auto resolve = [&](std::string_view name) {
            const auto* setting = store.get<ESM::GameSetting>().searchStatic(ESM::RefId::stringRefId(name));
            if (!setting)
                throw std::runtime_error("Prepared NPC faction setting is unavailable");
            return setting->mValue.getInteger();
        };
        PreparedNpcFactionReputation result{
            settings.mFaction ? *settings.mFaction : resolve("iAutoRepFacMod"),
            settings.mLevel ? *settings.mLevel : resolve("iAutoRepLevMod"),
            base.getFactionRank(), stats.getLevel()};
        stats.setReputation(checkedNpcFactionReputation(
            result.mFactionModifier, result.mLevelModifier, result.mRank, result.mLevel));
        return result;
    }
}
