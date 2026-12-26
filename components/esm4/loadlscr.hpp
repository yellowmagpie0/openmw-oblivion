#ifndef OPENMW_ESM4_LOADLSCR_H
#define OPENMW_ESM4_LOADLSCR_H

#include <components/esm/defs.hpp>
#include <components/esm/formid.hpp>
#include <components/esm/formkey.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace ESM4
{
    class Reader;

    struct LoadScreen
    {
        static constexpr ESM::RecNameInts sRecordId = ESM::REC_LSCR4;

        struct Location
        {
            ESM::FormKey mCell;
            ESM::FormKey mWorld;
            std::int16_t mX = 0;
            std::int16_t mY = 0;
        };

        ESM::FormId mId;
        ESM::FormKey mFormKey;
        std::uint32_t mFlags = 0;
        std::string mEditorId;
        std::string mIcon;
        std::string mDescription;
        std::vector<Location> mLocations;

        void load(Reader& reader);
        bool matches(const ESM::FormKey& cell, const ESM::FormKey& world, int x, int y) const;
    };
}

#endif
