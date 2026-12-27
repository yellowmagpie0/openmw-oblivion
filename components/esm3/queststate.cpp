#include "queststate.hpp"

#include "esmreader.hpp"
#include "esmwriter.hpp"

namespace ESM
{

    void QuestState::load(ESMReader& esm)
    {
        mTopic = esm.getHNRefId("YETO");
        esm.getHNOT(mState, "QSTA");
        esm.getHNOT(mFinished, "QFIN");
    }

    void QuestState::save(ESMWriter& esm) const
    {
        esm.writeHNRefId("YETO", mTopic);
        esm.writeHNT("QSTA", mState);
        esm.writeHNT("QFIN", mFinished);
    }

    void TrackedQuest::load(ESMReader& esm)
    {
        mQuest = FormKey::deserialize(esm.getHNString("ID__"));
        mDates.clear();
        while (esm.isNextSub("QID_"))
        {
            auto quest = FormKey::deserialize(esm.getHString());
            std::int32_t stage;
            std::uint32_t ordinal;
            Date date;
            esm.getHNT(stage, "STGE");
            esm.getHNT(ordinal, "NOTE");
            esm.getHNT("DATE", date.mDay, date.mMonth, date.mYear);
            if (!quest.isContent() || date.mDay < 1 || date.mDay > 31 || date.mMonth < 0 || date.mMonth >= 12)
                esm.fail("Invalid dated quest entry");
            if (!mDates.emplace(Entry{ std::move(quest), stage, ordinal }, date).second)
                esm.fail("Duplicate dated quest entry");
        }
    }

    void TrackedQuest::save(ESMWriter& esm) const
    {
        esm.writeHNString("ID__", mQuest.serialize());
        for (const auto& [entry, date] : mDates)
        {
            const auto& [quest, stage, ordinal] = entry;
            esm.writeHNString("QID_", quest.serialize());
            esm.writeHNT("STGE", stage);
            esm.writeHNT("NOTE", ordinal);
            const std::int32_t fields[]{ date.mDay, date.mMonth, date.mYear };
            esm.writeHNT("DATE", fields);
        }
    }

}
