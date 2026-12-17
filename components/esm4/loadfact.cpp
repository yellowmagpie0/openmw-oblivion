#include <components/esm4/tes4format.hpp>
#include "loadfact.hpp"

#include <bit>
#include <cmath>
#include <stdexcept>

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"

namespace ESM4
{
    void Faction::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("FACT semantic decoder supports TES4 only");
        constexpr auto recordFlags = static_cast<unsigned>(FactionFlag::Hidden)
            | static_cast<unsigned>(FactionFlag::Evil) | static_cast<unsigned>(FactionFlag::SpecialCombat);
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            switch (sub.mType)
            {
                case ESM::fourCC("DATA"):
                    if (mFactionFlags || sub.mData.size() != 1 || (sub.mData[0] & ~recordFlags))
                        reader.fail("FACT invalid or duplicate DATA flags");
                    mFactionFlags = sub.mData[0];
                    break;
                case ESM::fourCC("CNAM"):
                {
                    if (mCrimeMultiplier || sub.mData.size() != 4)
                        reader.fail("FACT invalid or duplicate CNAM");
                    const float value = OblivionFields(sub.mData).read<float>();
                    if (!std::isfinite(value) || value < 0)
                        reader.fail("FACT invalid crime multiplier");
                    mCrimeMultiplier = value;
                    break;
                }
                case ESM::fourCC("XNAM"):
                {
                    if (sub.mData.size() != 8)
                        reader.fail("FACT XNAM must contain a faction and signed reaction");
                    OblivionFields fields(sub.mData);
                    mRelationships.push_back({ reader.resolveRawFormId(ESM::FormId::fromUint32(fields.integer())),
                        fields.read<std::int32_t>() });
                    break;
                }
            }
        }
        if (!mFactionFlags && !(mFlags & Rec_Deleted))
            reader.fail("FACT is missing required DATA");
    }
}
