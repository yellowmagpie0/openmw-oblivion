#ifndef OPENMW_MWWORLD_OBLIVIONQUESTGUIDANCE_H
#define OPENMW_MWWORLD_OBLIVIONQUESTGUIDANCE_H

#include "questobjective.hpp"

namespace MWBase
{
    class World;
}

namespace ESM4
{
    struct Quest;
    struct RuntimeQuestJournalStage;
    struct RuntimeQuestState;
}

namespace MWWorld
{
    class World;
    class OblivionScriptManager;
    struct OblivionJournalStep
    {
        int mStage;
        std::string mText;
    };

    struct OblivionJournalQuest
    {
        ESM::FormKey mQuest;
        std::string mTitle;
        std::vector<OblivionJournalStep> mSteps;
        bool mFinished = false;
        bool mIncompleteHistory = false;
    };

    std::vector<OblivionJournalQuest> getOblivionJournal(const MWBase::World& world);
    bool isOblivionQuestFinished(const World& world, const OblivionScriptManager& scripts,
        const ESM4::Quest& quest, const ESM4::RuntimeQuestState& state);
    std::string getOblivionJournalDebug(const MWBase::World& world, const ESM::FormKey& quest);
    std::optional<QuestObjective> getOblivionQuestObjective(MWBase::World& world, const ESM::FormKey& tracked = {});
    std::optional<ESM4::RuntimeQuestJournalStage> evaluateOblivionStageEntries(World& world,
        const OblivionScriptManager& scripts, const ESM4::Quest& quest, int stage, std::vector<std::uint32_t>& eligible);
}

#endif
