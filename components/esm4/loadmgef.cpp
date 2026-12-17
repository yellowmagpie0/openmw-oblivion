#include <components/esm4/tes4format.hpp>
#include "loadmgef.hpp"

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"
#include "oblivionmagiclayout.hpp"

#include <algorithm>
#include <bit>
#include <span>
#include <stdexcept>

namespace ESM4
{
    void EffectSetting::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("MGEF semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        std::uint32_t lightId = 0;
        for (const auto& sub : mSubRecords)
        {
            const auto& bytes = sub.mData;
            if (sub.mType == ESM::fourCC("EDID"))
            {
                if (mEffectCode || (bytes.size() != 4 && bytes.size() != 5)
                    || (bytes.size() == 5 && bytes[4] != 0)
                    || std::find(bytes.begin(), bytes.begin() + 4, std::uint8_t{0}) != bytes.begin() + 4)
                    reader.fail("MGEF requires one four-character EDID");
                mEffectCode = OblivionFields(bytes).integer();
            }
            else if (sub.mType == ESM::fourCC("DATA"))
            {
                if (mData || !MagicLayout::validEffectSize(bytes.size()))
                    reader.fail("MGEF requires one 24-68 byte DATA in four-byte increments");
                OblivionFields fields(bytes);
                EffectSettingData data{ fields.integer(), fields.read<float>(), fields.integer(), fields.integer(),
                    fields.read<std::int32_t>(), fields.read<std::uint16_t>(), fields.read<std::uint16_t>(), {}, {} };
                if (MagicLayout::hasAssociatedForm(data.mFlags))
                    data.mAssociatedForm = reader.resolveRawFormId(ESM::FormId::fromUint32(data.mAssociatedData));
                const auto optionalId = [&](std::size_t offset) {
                    if (bytes.size() < offset + sizeof(std::uint32_t))
                        return std::uint32_t{};
                    return OblivionFields(std::span(bytes).subspan(offset)).integer();
                };
                lightId = optionalId(MagicLayout::Light);
                if (const auto sound = optionalId(MagicLayout::CastSound))
                    data.mCastSound = reader.resolveRawFormId(ESM::FormId::fromUint32(sound));
                mData = std::move(data);
            }
        }
        if (!(mFlags & Rec_Deleted) && (!mEffectCode || !mData))
            reader.fail("MGEF is missing required EDID or DATA");
        if (mData && lightId != 0)
            mData->mLight = reader.resolveRawFormId(ESM::FormId::fromUint32(lightId));
    }

    void EffectSetting::preparePassiveValueModifierDefinition(const EffectSetting* previous)
    {
        mPassiveValueModifierDefinition.reset();
        if ((mFlags & Rec_Deleted) || !mEffectCode || !mData)
            return;
        const auto compiled = compiledPassiveValueModifierDefinition(*mEffectCode);
        if (!compiled)
            return;
        auto prior = *compiled;
        if (previous && previous->mEffectCode == mEffectCode)
        {
            if (!previous->mPassiveValueModifierDefinition)
                throw std::invalid_argument("native passive definition predecessor has no prepared history");
            prior = *previous->mPassiveValueModifierDefinition;
        }
        mPassiveValueModifierDefinition = mergeLoadedEffectSetting(prior, *mData);
    }

}
