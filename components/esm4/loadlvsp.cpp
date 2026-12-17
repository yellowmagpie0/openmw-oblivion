#include <components/esm4/randomdraw.hpp>
#include <components/esm4/tes4format.hpp>
#include "loadlvsp.hpp"

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"

#include <algorithm>
#include <stdexcept>

namespace ESM4
{
    SingleLevelledSpellSelection selectSingleLevelledSpell(const LevelledSpell& source,
        std::uint32_t childSchool, const std::array<std::int32_t, 6>& magicSkills,
        std::span<const std::uint16_t> randomWords)
    {
        if (!source.mChanceNone || *source.mChanceNone > ESM4::FullPercent || !source.mListFlags
            || (*source.mListFlags & ~3u) || source.mEntries.empty() || childSchool >= magicSkills.size()
            || std::any_of(source.mEntries.begin(), source.mEntries.end(), [&](const auto& entry) {
                return entry.mCount != 1 || entry.mSpellKey.isNull() || entry.mLevel != source.mEntries.front().mLevel;
            }))
            throw std::invalid_argument("unsupported native leveled spell source");
        SingleLevelledSpellSelection result;
        const auto draw = [&]() {
            if (result.mDraws >= randomWords.size() || !ESM4::RandomDraw::validRaw(randomWords[result.mDraws]))
                throw std::invalid_argument("missing or invalid native leveled spell random word");
            return randomWords[result.mDraws++];
        };
        for (unsigned school = 0; school < magicSkills.size(); ++school)
        {
            if (*source.mChanceNone && draw() % ESM4::RandomDraw::PercentileCount < *source.mChanceNone)
                continue;
            if (school != childSchool
                || source.mEntries[0].mLevel > static_cast<std::uint16_t>(magicSkills[school]))
                continue;
            result.mSpell = source.mEntries[draw() % source.mEntries.size()].mSpellKey;
        }
        return result;
    }

    bool LevelledSpell::containsSpell(const ESM::FormKey& key) const
    {
        return std::any_of(mEntries.begin(), mEntries.end(), [&](const auto& entry) { return entry.mSpellKey == key; });
    }

    void LevelledSpell::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("LVSP semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            const auto& bytes = sub.mData;
            if (sub.mType == ESM::fourCC("LVLD"))
            {
                if (mChanceNone || bytes.size() != 1 || bytes[0] > ESM4::FullPercent)
                    reader.fail("LVSP requires one percentage byte LVLD");
                mChanceNone = bytes[0];
            }
            else if (sub.mType == ESM::fourCC("LVLF"))
            {
                if (mListFlags || bytes.size() != 1 || (bytes[0] & ~7u))
                    reader.fail("LVSP requires one known flags byte LVLF");
                mListFlags = bytes[0];
            }
            else if (sub.mType == ESM::fourCC("LVLO"))
            {
                OblivionFields fields(bytes);
                const auto level = fields.read<std::uint16_t>();
                fields.bytes<2>(); // Reserved
                auto id = ESM::FormId::fromUint32(fields.integer());
                const auto count = fields.read<std::uint16_t>();
                fields.bytes<2>();
                fields.requireEnd();
                const auto key = reader.resolveRawFormId(id);
                reader.adjustFormId(id);
                mEntries.push_back({ level, id, key, count });
            }
        }
        if (!(mFlags & Rec_Deleted) && (!mChanceNone || !mListFlags))
            reader.fail("LVSP is missing LVLD or LVLF");
    }
}
