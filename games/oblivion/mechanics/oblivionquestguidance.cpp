#include <games/oblivion/world/combatservice.hpp>
#include "oblivionquestguidance.hpp"
#include <games/oblivion/world/oblivionactorstats.hpp>

#include <algorithm>
#include <deque>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

#include <components/esm4/aiconditions.hpp>
#include <games/oblivion/rules/cellcondition.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm/util.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivioncombat.hpp"

#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldspaceutils.hpp>

namespace MWWorld
{
    namespace QuestProjection
    {
        const World* getNativeWorld(const MWBase::World& world)
        {
            return world.getGameProfile() == ESM::GameProfile::Oblivion ? dynamic_cast<const World*>(&world) : nullptr;
        }

        std::optional<double> questConditionGlobal(const MWBase::World& world, const ESM::FormKey& key)
        {
            const auto& store = world.getStore();
            if (const auto* global = store.search<ESM4::GlobalVariable>(key))
            {
                if (Misc::StringUtils::ciEqual(global->mEditorId, "GameHour"))
                    return world.getTimeStamp().getHour();
                return world.getGlobalFloat(GlobalVariableName(global->mEditorId));
            }
            return std::nullopt;
        }

        ESM4::NativeConditionEvaluationContext questConditionContext(
            const MWBase::World& world, const OblivionScriptManager& scripts)
        {
            ESM4::NativeConditionEvaluationContext context;
            const auto player = world.getPlayerConstPtr();
            context.mHasActor = !player.isEmpty() && player.isInCell();
            context.mResolveGlobal = [&world](const ESM::FormKey& key) { return questConditionGlobal(world, key); };
            context.mResolve = [&world, &scripts, player](
                                   const ESM4::PackageCondition& condition, ESM4::ConditionSubject subject, bool) {
                using Value = ESM4::ConditionValue;
                const auto& key = condition.mParameter1.mReferenceKey;
                switch (condition.mFunction)
                {
                    // Match the PC script host, including when a controller is connected.
                    case ESM4::FUN_IsXBox:
                        return Value::value(0);
                    case ESM4::FUN_GetPlayerInSEWorld:
                    {
                        // The realm is a saved actor value. An interior or a
                        // city sharing its parent's map cannot identify it.
                        const auto* native = getNativeWorld(world);
                        const auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
                        const auto realm = combat ? combat->playerInShiveringIsles() : std::nullopt;
                        return realm ? Value::value(*realm) : Value::missing();
                    }
                    case ESM4::FUN_GetQuestRunning:
                    case ESM4::FUN_GetStage:
                    case ESM4::FUN_GetStageDone:
                    {
                        const auto* state = scripts.findQuestState(key);
                        if (condition.mFunction == ESM4::FUN_GetQuestRunning)
                            return Value::value(state && state->mRunning);
                        if (condition.mFunction == ESM4::FUN_GetStage)
                            return Value::value(state ? state->mStage : 0);
                        return Value::value(state
                            && std::ranges::binary_search(state->mCompletedStages, condition.mParameter2.mNumber));
                    }
                    case ESM4::FUN_GetGlobalValue:
                        if (const auto value = questConditionGlobal(world, key))
                            return Value::value(*value);
                        return Value::missing();
                    case ESM4::FUN_GetDeadCount:
                        if (const auto* native = getNativeWorld(world); native && MWMechanics::combatService(*native))
                            return Value::value(MWMechanics::combatService(*native)->getDeadCount(key));
                        return Value::missing();
                    case ESM4::FUN_GetScriptVariable:
                    case ESM4::FUN_GetQuestVariable:
                        if (const auto value = condition.mFunction == ESM4::FUN_GetScriptVariable
                                ? scripts.scriptVariable(key, condition.mParameter2.mNumber)
                                : scripts.questVariable(key, condition.mParameter2.mNumber))
                            return Value::value(*value);
                        return Value::missing();
                    case ESM4::FUN_IsInInterior:
                    case ESM4::FUN_GetInWorldspace:
                    {
                        if (subject != ESM4::ConditionSubject::Self || player.isEmpty() || !player.isInCell())
                            return Value::missing();
                        const auto& cell = *player.getCell();
                        if (condition.mFunction == ESM4::FUN_IsInInterior)
                            return Value::value(!cell.isExterior());
                        // A city's streets and its parent may share an atlas,
                        // but the palace gate checks the actual worldspace.
                        const auto* space = world.getStore().search<ESM4::World>(key);
                        return Value::value(space && cell.isExterior()
                            && cell.getCell()->getWorldSpace() == ESM::RefId(space->mId));
                    }
                    case ESM4::FUN_GetInCell:
                    case ESM4::FUN_GetInCellParam:
                    {
                        if (subject != ESM4::ConditionSubject::Self || player.isEmpty() || !player.isInCell())
                            return Value::missing();
                        const auto reference = condition.mFunction == ESM4::FUN_GetInCellParam
                            && !condition.mParameter2.mReferenceKey.isNull() ? condition.mParameter2.mReferenceKey
                            : ESM::FormKey::dynamic("player", 1);
                        if (const auto* native = getNativeWorld(world); native && MWMechanics::packageService(*native))
                            return Value::value(MWMechanics::packageService(*native)->referenceInCell(reference, key));
                        return Value::missing();
                    }
                    default:
                        return Value::unsupported();
                }
            };
            return context;
        }

        bool reached(const ESM4::RuntimeQuestState& state, int stage)
        {
            return std::ranges::binary_search(state.mCompletedStages, stage);
        }

        void appendNote(OblivionJournalQuest& row, const ESM4::Quest::JournalEntry& entry, std::uint32_t ordinal)
        {
            row.mFinished |= (entry.mFlags & ESM4::Quest::JournalEntry::CompleteQuest) != 0;
            if (!entry.mText.empty() && std::ranges::none_of(row.mSteps, [&](const auto& step) {
                    return step.mStage == entry.mStage && step.mText == entry.mText;
                }))
                row.mSteps.push_back({ entry.mStage, ordinal, entry.mText });
        }

        OblivionJournalQuest projectQuest(const ESM4::Quest& quest, const ESM4::RuntimeQuestState& state,
            const ESM4::NativeConditionEvaluationContext& context)
        {
            OblivionJournalQuest row{ quest.mFormKey, quest.mQuestName, {} };
            row.mFinished = state.mCompleted;
            std::map<int, std::vector<const ESM4::Quest::JournalEntry*>> byStage;
            for (const auto& entry : quest.mJournalEntries)
                if (reached(state, entry.mStage))
                    byStage[entry.mStage].push_back(&entry);

            std::set<int> captured;
            for (const auto& update : state.mJournal)
                captured.insert(update.mStage);
            // Stages recorded before the journal existed precede new events.
            // Historical conditions may have changed since SetStage.
            for (const auto& [stage, entries] : byStage)
            {
                if (captured.contains(stage))
                    continue;
                for (std::uint32_t ordinal = 0; ordinal < entries.size(); ++ordinal)
                {
                    const auto* entry = entries[ordinal];
                    if (entry->mConditions.empty())
                    {
                        appendNote(row, *entry, ordinal);
                        continue;
                    }
                    row.mIncompleteHistory
                        |= !entry->mText.empty() || (entry->mFlags & ESM4::Quest::JournalEntry::CompleteQuest) != 0;
                    if (entry->mFlags & ESM4::Quest::JournalEntry::CompleteQuest)
                        row.mFinished |= ESM4::evaluateNativeConditions(entry->mConditions, context)
                            == ESM4::ConditionResult::True;
                }
            }
            for (const auto& update : state.mJournal)
            {
                row.mIncompleteHistory |= update.mUnresolved;
                const auto entries = byStage.find(update.mStage);
                for (const auto ordinal : update.mEntries)
                {
                    if (entries == byStage.end() || ordinal >= entries->second.size())
                        row.mIncompleteHistory = true;
                    else
                        appendNote(row, *entries->second[ordinal], ordinal);
                }
            }
            return row;
        }

    }

    using namespace QuestProjection;

    bool isOblivionQuestFinished(const World& world, const OblivionScriptManager& scripts,
        const ESM4::Quest& quest, const ESM4::RuntimeQuestState& state)
    {
        return projectQuest(quest, state, questConditionContext(world, scripts)).mFinished;
    }

    std::optional<ESM4::RuntimeQuestJournalStage> evaluateOblivionStageEntries(World& world,
        const OblivionScriptManager& scripts, const ESM4::Quest& quest, int stage, std::vector<std::uint32_t>& eligible)
    {
        const auto context = questConditionContext(world, scripts);
        const auto* ai = MWMechanics::packageService(world);
        const auto player = world.getPlayerPtr();
        ESM4::RuntimeQuestJournalStage update;
        update.mStage = stage;
        std::uint32_t ordinal = 0;
        bool hasJournalEntry = false;
        for (const auto& entry : quest.mJournalEntries)
        {
            if (entry.mStage != stage)
                continue;
            const auto index = ordinal++;
            const bool journal = !quest.mQuestName.empty()
                && (!entry.mText.empty() || (entry.mFlags & ESM4::Quest::JournalEntry::CompleteQuest));
            hasJournalEntry |= journal;
            auto result = ESM4::evaluateNativeConditions(entry.mConditions, context);
            if (result != ESM4::ConditionResult::True && result != ESM4::ConditionResult::False && ai)
                result = ai->evaluateNativeIdleConditions(player, entry.mConditions, {});
            if (result == ESM4::ConditionResult::True)
            {
                eligible.push_back(index);
                if (journal)
                    update.mEntries.push_back(index);
            }
            else if (journal && result != ESM4::ConditionResult::False)
                update.mUnresolved = true;
        }
        if (!hasJournalEntry)
            return std::nullopt;
        return update;
    }
}
