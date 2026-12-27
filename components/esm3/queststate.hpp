#ifndef OPENMW_ESM_QUESTSTATE_H
#define OPENMW_ESM_QUESTSTATE_H

#include <components/esm/refid.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm/fourcc.hpp>
#include <map>
#include <string>
#include <tuple>

namespace ESM
{
    class ESMReader;
    class ESMWriter;

    // format 0, saved games only

    struct QuestState
    {
        ESM::RefId mTopic; // lower case id
        int32_t mState;
        unsigned char mFinished;

        void load(ESMReader& esm);
        void save(ESMWriter& esm) const;
    };

    struct TrackedQuest
    {
        static constexpr auto sRecordId = fourCC("TQST");
        FormKey mQuest;

        // Optional presentation history. A stage may have several notes,
        // and repeatable stages can earn a different branch on another day.
        using Entry = std::tuple<FormKey, std::int32_t, std::uint32_t>;
        struct Date
        {
            std::int32_t mDay;
            std::int32_t mMonth;
            std::int32_t mYear;
            bool operator==(const Date&) const = default;
        };
        std::map<Entry, Date> mDates;

        void load(ESMReader& esm);
        void save(ESMWriter& esm) const;
    };
}

#endif
