#ifndef OPENMW_MWWORLD_OBLIVIONQUESTGUIDANCE_H
#define OPENMW_MWWORLD_OBLIVIONQUESTGUIDANCE_H

#include <apps/openmw/mwworld/questobjective.hpp>

namespace MWBase
{
    class World;
}

namespace ESM4
{
    struct Quest;
    struct NativeConditionEvaluationContext;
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
        std::uint32_t mOrdinal;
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

    namespace QuestProjection
    {
        const World* getNativeWorld(const MWBase::World& world);
        ESM4::NativeConditionEvaluationContext questConditionContext(
            const MWBase::World& world, const OblivionScriptManager& scripts);
        bool reached(const ESM4::RuntimeQuestState& state, int stage);
        OblivionJournalQuest projectQuest(const ESM4::Quest& quest, const ESM4::RuntimeQuestState& state,
            const ESM4::NativeConditionEvaluationContext& context);
    }

    bool isOblivionQuestFinished(const World& world, const OblivionScriptManager& scripts,
        const ESM4::Quest& quest, const ESM4::RuntimeQuestState& state);
    std::optional<ESM4::RuntimeQuestJournalStage> evaluateOblivionStageEntries(World& world,
        const OblivionScriptManager& scripts, const ESM4::Quest& quest, int stage, std::vector<std::uint32_t>& eligible);
}

#endif
