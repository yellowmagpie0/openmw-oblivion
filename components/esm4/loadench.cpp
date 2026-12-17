#include <components/esm4/tes4format.hpp>
#include "loadench.hpp"

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"
#include "oblivionmagiclayout.hpp"

namespace ESM4
{
    void Enchantment::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("ENCH semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            if (sub.mType != ESM::fourCC("ENIT"))
                continue;
            const auto& bytes = sub.mData;
            if (mData || bytes.size() != MagicLayout::MagicItemHeaderSize)
                reader.fail("ENCH requires one 16-byte ENIT");
            OblivionFields fields(bytes);
            mData = EnchantmentData{ fields.integer(), fields.integer(), fields.integer(), fields.byte(), fields.bytes<3>() };
        }
        if (!(mFlags & Rec_Deleted) && !mData)
            reader.fail("ENCH is missing required ENIT");
        decodeMagicItemEffects(reader, *this, mEffects);
    }
}
