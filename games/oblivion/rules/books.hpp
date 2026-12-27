#pragma once

#include <components/esm4/loadbook.hpp>

namespace Oblivion
{
    // Spell scrolls normally have no reading text. Notes and illustrated
    // scrolls use the same BOOK flag and still need the reader.
    inline bool takeSpellScrollDirectly(const ESM4::Book& book)
    {
        return (book.mData.flags & (ESM4::Book::Flag_Scroll | ESM4::Book::Flag_NoTake)) == ESM4::Book::Flag_Scroll
            && !book.mEnchantment.isZeroOrUnset() && book.mText.find_first_not_of(" \t\r\n") == std::string::npos;
    }
}
