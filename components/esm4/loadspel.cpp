#include <components/esm4/tes4format.hpp>
#include "loadspel.hpp"

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"
#include "oblivionmagiclayout.hpp"

#include <algorithm>
#include <span>

namespace ESM4
{
    namespace
    {
        std::string text(const std::vector<std::uint8_t>& bytes)
        {
            return {bytes.begin(), std::find(bytes.begin(), bytes.end(), std::uint8_t{0})};
        }
    }

    bool MagicLayout::collectEffectSubRecord(Reader& reader, RawRecord& magic)
    {
        const auto& header = reader.subRecordHeader();
        if (header.typeId != ESM::fourCC("EFID") && header.typeId != ESM::fourCC("EFIT")
            && header.typeId != ESM::fourCC("SCIT") && header.typeId != ESM::fourCC("FULL"))
            return false;
        RawSubRecord sub;
        sub.mType = header.typeId;
        sub.mData.resize(header.dataSize);
        if (!sub.mData.empty() && !reader.get(sub.mData.data(), sub.mData.size()))
            reader.fail("Truncated magic effect subrecord");
        reader.recordCurrentSubRecordFormIds(std::span<const std::uint8_t>(sub.mData));
        magic.mSubRecords.push_back(std::move(sub));
        return true;
    }

    void decodeMagicItemEffects(Reader& reader, RawRecord& record, std::vector<SpellEffect>& effects)
    {
        // FULL after SCIT is the effect name, not the record's display name.
        record.mFullName.clear();
        std::optional<std::uint32_t> pending;
        for (const auto& sub : record.mSubRecords)
        {
            const auto& bytes = sub.mData;
            if (sub.mType == ESM::fourCC("EFID"))
            {
                if (pending || bytes.size() != 4)
                    reader.fail("Magic item EFID requires four bytes and a paired EFIT");
                pending = OblivionFields(bytes).integer();
            }
            else if (sub.mType == ESM::fourCC("EFIT"))
            {
                OblivionFields fields(bytes);
                if (!pending || bytes.size() != MagicLayout::EffectItemSize || fields.integer() != *pending)
                    reader.fail("Magic item EFIT requires 24 bytes matching the preceding EFID");
                effects.push_back({ *pending, fields.integer(), fields.integer(), fields.integer(),
                    fields.integer(), fields.integer(), {} });
                pending.reset();
            }
            else if (sub.mType == ESM::fourCC("SCIT"))
            {
                if (pending || effects.empty() || effects.back().mScriptEffect
                    || !MagicLayout::validScriptEffectSize(bytes.size()))
                    reader.fail("Magic item SCIT requires one 4-, 12- or 16-byte script effect after EFIT");
                OblivionFields fields(bytes);
                SpellScriptEffect script;
                script.mScript = reader.resolveRawFormId(ESM::FormId::fromUint32(fields.integer()));
                if (!fields.empty())
                {
                    script.mSchool = fields.integer();
                    script.mVisualEffect = fields.integer();
                }
                if (!fields.empty())
                {
                    script.mFlags = fields.byte();
                    script.mPadding = fields.bytes<3>();
                }
                fields.requireEnd();
                effects.back().mScriptEffect = std::move(script);
            }
            else if (sub.mType == ESM::fourCC("FULL"))
            {
                if (effects.empty() && !pending)
                    record.mFullName = text(bytes);
                else if (!pending && !effects.empty() && effects.back().mScriptEffect)
                {
                    auto& name = effects.back().mScriptEffect->mName;
                    if (name)
                        reader.fail("Magic item script effect has duplicate FULL");
                    name = text(bytes);
                }
            }
        }
        if (pending)
            reader.fail("Magic item EFID has no EFIT");
    }

    void Spell::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("SPEL semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            if (sub.mType != ESM::fourCC("SPIT"))
                continue;
            const auto& bytes = sub.mData;
            if (mData || bytes.size() != MagicLayout::MagicItemHeaderSize)
                reader.fail("SPEL requires one 16-byte SPIT");
            OblivionFields fields(bytes);
            mData = SpellData{ fields.integer(), fields.integer(), fields.integer(), fields.byte(), fields.bytes<3>() };
        }
        if (!(mFlags & Rec_Deleted) && !mData)
            reader.fail("SPEL is missing required SPIT");
        decodeMagicItemEffects(reader, *this, mEffects);
    }
}
