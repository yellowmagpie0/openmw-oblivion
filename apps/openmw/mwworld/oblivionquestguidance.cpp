#include "oblivionquestguidance.hpp"
#include "oblivionactorstats.hpp"

#include <algorithm>
#include <deque>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

#include <components/esm4/aiconditions.hpp>
#include <components/esm4/cellcondition.hpp>
#include <components/esm4/crimerules.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm/util.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/esm4/runtimereferences.hpp>

#include "../mwbase/environment.hpp"
#include "../mwmechanics/oblivionai.hpp"
#include "../mwmechanics/oblivioncombat.hpp"

#include "class.hpp"
#include "oblivionscriptmanager.hpp"
#include "obliviontrespass.hpp"
#include "worldimp.hpp"
#include "worldspaceutils.hpp"

namespace MWMechanics
{
    bool OblivionAiService::referenceInCell(const ESM::FormKey& reference, const ESM::FormKey& cell) const
    {
        const auto key = ESM4::runtimeReferenceKey(reference);
        ESM::FormKey actual;
        // An offscreen trip can finish before the resident pointer changes cells.
        if (const auto it = mActors.find(key); it != mActors.end() && it->second.mAbstractPositionDirty)
            actual = it->second.mState.mLastValidCell;
        if (actual.isNull())
        {
            const auto ptr = loadedPtrFor(key);
            if (!ptr.isEmpty())
            {
                if (!ptr.isInCell() || ptr.getBase()->isDeleted())
                    return false;
                actual = cellKey(ptr);
            }
            else if (const auto* actor = state(key); actor && !actor->mLastValidCell.isNull())
                actual = actor->mLastValidCell;
            else if (const auto* saved = savedReferenceState(key))
            {
                if (saved->mDeleted)
                    return false;
                actual = saved->mCell;
            }
            else if (const auto it = mUnloadedLocationByReference.find(key); it != mUnloadedLocationByReference.end())
                actual = mUnloadedLocations[it->second].mCell;
        }
        const auto& cells = mWorld.getStore().get<ESM4::Cell>();
        return ESM4::cellConditionMatches(cells.search(actual), cells.search(cell));
    }

    std::vector<ESM::FormKey> OblivionAiService::nearbyMapMarkers(const MWWorld::Ptr& player, float radius) const
    {
        std::vector<ESM::FormKey> result;
        if (player.isEmpty() || !player.isInCell() || !player.getCell()->isExterior() || radius <= 0)
            return result;
        const auto& space = player.getCell()->getCell()->getWorldSpace();
        const auto position = player.getRefData().getPosition().asVec3();
        for (const auto index : mNamedMapMarkers)
        {
            const auto& marker = mUnloadedLocations[index];
            if ((marker.mPosition - position).length2() >= radius * radius)
                continue;
            const auto* cell = mWorld.mStore.search<ESM4::Cell>(marker.mCell);
            if (cell && cell->isExterior() && cell->mParent == space)
                result.push_back(marker.mReference);
        }
        return result;
    }

}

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
                    case 56: // GetQuestRunning
                    case 58: // GetStage
                    case 59: // GetStageDone
                    {
                        const auto* state = scripts.findQuestState(key);
                        if (condition.mFunction == 56)
                            return Value::value(state && state->mRunning);
                        if (condition.mFunction == 58)
                            return Value::value(state ? state->mStage : 0);
                        return Value::value(state
                            && std::ranges::binary_search(state->mCompletedStages, condition.mParameter2.mNumber));
                    }
                    case 74: // GetGlobalValue
                        if (const auto value = questConditionGlobal(world, key))
                            return Value::value(*value);
                        return Value::missing();
                    case ESM4::FUN_GetDeadCount:
                        if (const auto* native = getNativeWorld(world); native && native->getOblivionCombatService())
                            return Value::value(native->getOblivionCombatService()->getDeadCount(key));
                        return Value::missing();
                    case 53: // GetScriptVariable
                    case 79: // GetQuestVariable
                        if (const auto value = condition.mFunction == 53
                                ? scripts.scriptVariable(key, condition.mParameter2.mNumber)
                                : scripts.questVariable(key, condition.mParameter2.mNumber))
                            return Value::value(*value);
                        return Value::missing();
                    case 67: // GetInCell
                    case ESM4::FUN_GetInCellParam:
                    {
                        if (subject != ESM4::ConditionSubject::Self || player.isEmpty() || !player.isInCell())
                            return Value::missing();
                        const auto reference = condition.mFunction == ESM4::FUN_GetInCellParam
                            && !condition.mParameter2.mReferenceKey.isNull() ? condition.mParameter2.mReferenceKey
                            : ESM::FormKey::dynamic("player", 1);
                        if (const auto* native = getNativeWorld(world); native && native->getOblivionAiService())
                            return Value::value(native->getOblivionAiService()->referenceInCell(reference, key));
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

        void appendNote(OblivionJournalQuest& row, const ESM4::Quest::JournalEntry& entry)
        {
            row.mFinished |= (entry.mFlags & ESM4::Quest::JournalEntry::CompleteQuest) != 0;
            if (!entry.mText.empty() && std::ranges::none_of(row.mSteps, [&](const auto& step) {
                    return step.mStage == entry.mStage && step.mText == entry.mText;
                }))
                row.mSteps.push_back({ entry.mStage, entry.mText });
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
                for (const auto* entry : entries)
                {
                    if (entry->mConditions.empty())
                    {
                        appendNote(row, *entry);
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
                        appendNote(row, *entries->second[ordinal]);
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
        const auto* ai = world.getOblivionAiService();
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
