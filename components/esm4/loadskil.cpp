#include <components/esm4/tes4format.hpp>
#include "loadskil.hpp"

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"
#include "actorvalueids.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace ESM4
{
    SkillData decodeSkillData(std::span<const std::uint8_t> bytes)
    {
        OblivionFields fields(bytes);
        SkillData result{ fields.integer(), fields.integer(), fields.integer(),
            { fields.read<float>(), fields.read<float>() } };
        fields.requireEnd();
        if (!AV::isSkill(result.mActorValue) || !AV::isAttribute(result.mGoverningAttribute)
            || result.mSpecialization > 2 || !std::isfinite(result.mUseValues[0])
            || !std::isfinite(result.mUseValues[1]))
            throw std::runtime_error("unsupported TES4 SKIL definition");
        return result;
    }

    void Skill::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("SKIL semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            if (sub.mType == ESM::fourCC("INDX"))
            {
                if (mIndex || sub.mData.size() != 4)
                    reader.fail("SKIL requires one four-byte INDX");
                mIndex = OblivionFields(sub.mData).integer();
                if (!AV::isSkill(*mIndex))
                    reader.fail("SKIL INDX is not a native skill actor value");
            }
            else if (sub.mType == ESM::fourCC("DATA"))
            {
                if (mData)
                    reader.fail("SKIL has duplicate DATA");
                mData = decodeSkillData(sub.mData);
            }
        }
        if (!(mFlags & Rec_Deleted) && (!mIndex || !mData))
            reader.fail("SKIL is missing required INDX or DATA");
        if (mIndex && mData && *mIndex != mData->mActorValue)
            reader.fail("SKIL INDX disagrees with DATA actor value");
    }

    std::array<const Skill*, AV::SkillCount> resolveSkillDefinitions(std::span<const Skill* const> skills)
    {
        std::array<const Skill*, AV::SkillCount> result{};
        for (const auto* skill : skills)
        {
            if (!skill || (skill->mFlags & Rec_Deleted) || !skill->mIndex || !skill->mData
                || !AV::isSkill(*skill->mIndex) || *skill->mIndex != skill->mData->mActorValue
                || !AV::isAttribute(skill->mData->mGoverningAttribute) || skill->mData->mSpecialization > 2)
                throw std::invalid_argument("invalid winning native skill definition");
            auto& target = result[*skill->mIndex - AV::Armorer];
            if (target)
                throw std::invalid_argument("ambiguous winning native skill actor value");
            target = skill;
        }
        if (std::ranges::find(result, nullptr) != result.end())
            throw std::invalid_argument("incomplete winning native skill inventory");
        return result;
    }
}
