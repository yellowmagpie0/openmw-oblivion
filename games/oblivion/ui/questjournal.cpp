#include "questjournal.hpp"
#include "calendartext.hpp"

#include <stdexcept>
#include <utility>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>

namespace Oblivion::Ui
{
    std::optional<MWWorld::QuestObjective> QuestJournal::refreshObjective()
    {
        auto objective = MWWorld::getOblivionQuestObjective(*MWBase::Environment::get().getWorld(), mState.mQuest);
        // Retain a completed selection in TQST so loading the save does
        // not silently activate a different quest.
        if (objective && !mState.mQuest.isNull() && objective->mQuest != mState.mQuest)
            mState.mQuest = {};
        return objective;
    }

    void QuestJournal::recordDate(ESM::TrackedQuest::Entry entry, ESM::TrackedQuest::Date date)
    {
        if (date.mDay < 1 || date.mDay > 31 || date.mMonth < 0 || date.mMonth >= 12)
            return;
        mState.mDates.try_emplace(std::move(entry), date);
    }

    std::string QuestJournal::entryDate(
        const ESM::FormKey& quest, const MWWorld::OblivionJournalStep& note) const
    {
        const auto it = mState.mDates.find({ quest, note.mStage, note.mOrdinal });
        if (it == mState.mDates.end())
            return {};
        const auto& date = it->second;
        return journalDate(MWBase::Environment::get().getWorld()->getStore(),
            { 0.f, date.mDay, date.mMonth, date.mYear });
    }

    void QuestJournal::write(ESM::ESMWriter& writer) const
    {
        if (!countSavedGameRecords())
            return;
        writer.startRecord(ESM::TrackedQuest::sRecordId);
        mState.save(writer);
        writer.endRecord(ESM::TrackedQuest::sRecordId);
    }

    void QuestJournal::readRecord(ESM::ESMReader& reader, std::uint32_t type)
    {
        if (type != ESM::TrackedQuest::sRecordId)
            throw std::logic_error("Unexpected journal record");
        ESM::TrackedQuest tracked;
        tracked.load(reader);
        mState = std::move(tracked);
    }
}
