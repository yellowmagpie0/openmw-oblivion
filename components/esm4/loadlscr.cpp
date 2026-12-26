#include "loadlscr.hpp"

#include "reader.hpp"
#include "tes4format.hpp"
#include "tes4layout.hpp"

#include <algorithm>

namespace ESM4
{
    void LoadScreen::load(Reader& reader)
    {
        if (!isTes4Format(reader))
            reader.fail("LSCR decoder supports TES4 only");
        *this = {};
        mId = reader.getFormIdFromHeader();
        mFormKey = reader.getFormKeyFromHeader();
        mFlags = reader.hdr().record.flags;
        while (reader.getSubRecordHeader())
        {
            const auto& header = reader.subRecordHeader();
            switch (header.typeId)
            {
                case ESM::fourCC("EDID"): reader.getZString(mEditorId); break;
                case ESM::fourCC("ICON"): reader.getZString(mIcon); break;
                case ESM::fourCC("DESC"): reader.getLocalizedString(mDescription); break;
                case ESM::fourCC("LNAM"):
                    if (header.dataSize % Tes4Layout::LoadingScreenLocationSize != 0)
                        reader.fail("Invalid TES4 LSCR location size");
                    for (std::size_t offset = 0; offset < header.dataSize; offset += Tes4Layout::LoadingScreenLocationSize)
                    {
                        auto& entry = mLocations.emplace_back();
                        if (!reader.getFormKey(entry.mCell) || !reader.getFormKey(entry.mWorld)
                            || !reader.getExact(entry.mX) || !reader.getExact(entry.mY))
                            reader.fail("Truncated TES4 LSCR location");
                    }
                    break;
                default: reader.skipSubRecordData(); break;
            }
        }
    }

    bool LoadScreen::matches(const ESM::FormKey& cell, const ESM::FormKey& world, int x, int y) const
    {
        return mLocations.empty() || std::ranges::any_of(mLocations, [&](const Location& entry) {
            return (!entry.mCell.isNull() && entry.mCell == cell)
                || (!entry.mWorld.isNull() && entry.mWorld == world && entry.mX == x && entry.mY == y);
        });
    }
}
