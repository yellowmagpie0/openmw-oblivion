#ifndef OPENMW_OBLIVION_UI_QUESTJOURNAL_H
#define OPENMW_OBLIVION_UI_QUESTJOURNAL_H

#include "questguidance.hpp"
#include <apps/openmw/mwgui/gamejournal.hpp>
#include <components/esm3/queststate.hpp>

namespace Oblivion::Ui
{
    class QuestJournal final : public MWGui::GameJournal
    {
    public:
        const ESM::FormKey& tracked() const { return mState.mQuest; }
        void trackQuest(const ESM::FormKey& quest) { mState.mQuest = quest; }
        void recordDate(ESM::TrackedQuest::Entry entry, ESM::TrackedQuest::Date date);
        std::string entryDate(const ESM::FormKey& quest, const MWWorld::OblivionJournalStep& note) const;

        void clear() { mState = {}; }
        std::optional<MWWorld::QuestObjective> refreshObjective() override;
        std::size_t countSavedGameRecords() const override { return mState.mQuest.isNull() && mState.mDates.empty() ? 0 : 1; }
        void write(ESM::ESMWriter& writer) const override;
        void readRecord(ESM::ESMReader& reader, std::uint32_t type) override;

    private:
        ESM::TrackedQuest mState;
    };
}

#endif
