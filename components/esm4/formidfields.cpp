#include "tes4layout.hpp"
#include "formidfields.hpp"
#include "oblivioncondition.hpp"
#include "oblivionmagiclayout.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#include <components/esm/fourcc.hpp>

namespace ESM4
{
    namespace
    {
        using ESM::fourCC;

        std::uint16_t uint16(std::span<const std::uint8_t> data, std::size_t offset)
        {
            if (offset + 2 > data.size())
                throw std::runtime_error("Truncated TES4 FormID-bearing subrecord");
            return static_cast<std::uint16_t>(data[offset])
                | static_cast<std::uint16_t>(data[offset + 1]) << 8;
        }

        std::uint32_t uint32(std::span<const std::uint8_t> data, std::size_t offset)
        {
            if (offset + 4 > data.size())
                throw std::runtime_error("Truncated TES4 FormID-bearing subrecord");
            return static_cast<std::uint32_t>(data[offset])
                | static_cast<std::uint32_t>(data[offset + 1]) << 8
                | static_cast<std::uint32_t>(data[offset + 2]) << 16
                | static_cast<std::uint32_t>(data[offset + 3]) << 24;
        }

        std::vector<std::size_t> repeated(
            std::span<const std::uint8_t> data, std::size_t stride, std::size_t offset, const char* field)
        {
            if (data.empty())
                return {};
            if (data.size() % stride != 0 || offset + 4 > stride)
                throw std::runtime_error(std::string("Invalid TES4 ") + field + " payload size "
                    + std::to_string(data.size()));
            std::vector<std::size_t> result;
            result.reserve(data.size() / stride);
            for (std::size_t base = 0; base < data.size(); base += stride)
                result.push_back(base + offset);
            return result;
        }

        std::vector<std::size_t> conditionOffsets(std::span<const std::uint8_t> data)
        {
            using namespace Tes4Layout::Condition;
            if (data.size() < LegacySize || data.size() > ExtendedMaximum || data.size() % Tes4Layout::Word)
                throw std::runtime_error("Invalid TES4 condition payload size");
            std::vector<std::size_t> result;
            if ((data[0] & CTF_UseGlobal) != 0)
                result.push_back(Comparison);
            const auto mask = OblivionCondition::formParameters(uint16(data, Function));
            if (mask & OblivionCondition::First)
                result.push_back(FirstParameter);
            if (mask & OblivionCondition::Second)
                result.push_back(SecondParameter);
            if (data.size() >= ExtendedRunOn + sizeof(std::uint32_t) && uint32(data, ExtendedRunOn) != 0)
                result.push_back(ExtendedRunOn);
            return result;
        }

        bool isOneOf(std::uint32_t value, std::initializer_list<std::uint32_t> values)
        {
            return std::find(values.begin(), values.end(), value) != values.end();
        }
    }

    std::uint8_t conditionParameterFormIdMask(std::uint32_t function)
    {
        return OblivionCondition::formParameters(function);
    }

    bool mayContainFormIds(std::uint32_t recordType, std::uint32_t subRecordType)
    {
        if (subRecordType == fourCC("CTDA") || subRecordType == fourCC("CTDT"))
            return true;
        if (recordType == fourCC("BSGN"))
            return subRecordType == fourCC("SPLO");
        if (recordType == fourCC("CLMT"))
            return subRecordType == fourCC("WLST");
        if (recordType == fourCC("ENCH") || recordType == fourCC("SPEL"))
            return subRecordType == fourCC("SCIT");
        if (recordType == fourCC("FACT"))
            return subRecordType == fourCC("XNAM");
        if (recordType == fourCC("LSCR"))
            return subRecordType == fourCC("LNAM");
        if (recordType == fourCC("LVSP"))
            return subRecordType == fourCC("LVLO");
        if (recordType == fourCC("MGEF"))
            return subRecordType == fourCC("DATA");
        if (recordType == fourCC("WATR"))
            return subRecordType == fourCC("SNAM") || subRecordType == fourCC("GNAM");
        if (recordType == fourCC("WTHR"))
            return subRecordType == fourCC("SNAM");
        if (recordType == fourCC("ACHR"))
            return isOneOf(subRecordType, { fourCC("XHRS"), fourCC("XMRC"), fourCC("XPCI") });
        if (recordType == fourCC("INFO"))
            return isOneOf(subRecordType,
                { fourCC("TPIC"), fourCC("PNAM"), fourCC("NAME"), fourCC("TCLT"), fourCC("TCLF") });
        if (recordType == fourCC("QUST"))
            return subRecordType == fourCC("QSTA");
        if (recordType == fourCC("REFR"))
            return subRecordType == fourCC("XPCI");
        if (recordType == fourCC("REGN"))
            return isOneOf(subRecordType, { fourCC("RDOT"), fourCC("RDGS"), fourCC("RDWT") });
        return false;
    }

    std::vector<std::size_t> findFormIdOffsets(
        std::uint32_t recordType, std::uint32_t subRecordType, std::span<const std::uint8_t> data)
    {
        if (subRecordType == fourCC("CTDA") || subRecordType == fourCC("CTDT"))
            return conditionOffsets(data);

        if ((recordType == fourCC("BSGN") && subRecordType == fourCC("SPLO"))
            || ((recordType == fourCC("ENCH") || recordType == fourCC("SPEL"))
                && subRecordType == fourCC("SCIT"))
            || (recordType == fourCC("FACT") && subRecordType == fourCC("XNAM"))
            || (recordType == fourCC("WATR") && subRecordType == fourCC("SNAM"))
            || (recordType == fourCC("QUST") && subRecordType == fourCC("QSTA"))
            || (recordType == fourCC("REFR") && subRecordType == fourCC("XPCI"))
            || (recordType == fourCC("ACHR")
                && isOneOf(subRecordType, { fourCC("XHRS"), fourCC("XMRC"), fourCC("XPCI") }))
            || (recordType == fourCC("INFO")
                && isOneOf(subRecordType,
                    { fourCC("TPIC"), fourCC("PNAM"), fourCC("NAME"), fourCC("TCLT"), fourCC("TCLF") })))
        {
            if (data.empty())
                return {};
            if (data.size() < 4)
                throw std::runtime_error("Truncated TES4 FormID subrecord " + std::to_string(recordType) + '/'
                    + std::to_string(subRecordType) + " size " + std::to_string(data.size()));
            return { 0 };
        }

        if (recordType == fourCC("CLMT") && subRecordType == fourCC("WLST"))
            return repeated(data, Tes4Layout::WeatherChanceSize, 0, "CLMT/WLST");
        if (recordType == fourCC("LVSP") && subRecordType == fourCC("LVLO"))
            return repeated(data, Tes4Layout::LevelledEntrySize, Tes4Layout::Word, "LVSP/LVLO");
        if (recordType == fourCC("WTHR") && subRecordType == fourCC("SNAM"))
            return repeated(data, Tes4Layout::WeatherSoundSize, 0, "WTHR/SNAM");
        if (recordType == fourCC("REGN") && subRecordType == fourCC("RDGS"))
            return repeated(data, Tes4Layout::RegionGrassSize, 0, "REGN/RDGS");
        if (recordType == fourCC("REGN") && subRecordType == fourCC("RDWT"))
            return repeated(data, Tes4Layout::WeatherChanceSize, 0, "REGN/RDWT");
        if (recordType == fourCC("REGN") && subRecordType == fourCC("RDOT"))
        {
            if (data.empty())
                return {};
            // Some released records use an abbreviated single-object layout;
            // all revisions keep the object FormID in the first four bytes.
            if (data.size() % Tes4Layout::RegionObjectSize != 0)
            {
                if (data.size() < 4)
                    throw std::runtime_error("Invalid TES4 REGN/RDOT payload size "
                        + std::to_string(data.size()));
                return { 0 };
            }
            return repeated(data, Tes4Layout::RegionObjectSize, 0, "REGN/RDOT");
        }

        if (recordType == fourCC("LSCR") && subRecordType == fourCC("LNAM"))
        {
            const std::vector<std::size_t> direct
                = repeated(data, Tes4Layout::LoadingScreenLocationSize, 0, "LSCR/LNAM");
            std::vector<std::size_t> result;
            result.reserve(direct.size() * 2);
            for (const std::size_t offset : direct)
            {
                result.push_back(offset);
                result.push_back(offset + 4);
            }
            return result;
        }
        if (recordType == fourCC("WATR") && subRecordType == fourCC("GNAM"))
        {
            const std::vector<std::size_t> first = repeated(data, Tes4Layout::RelatedWaterSize, 0, "WATR/GNAM");
            std::vector<std::size_t> result;
            result.reserve(first.size() * Tes4Layout::WaterReferences.size());
            for (const std::size_t offset : first)
                for (const auto field : Tes4Layout::WaterReferences)
                    result.push_back(offset + field);
            return result;
        }
        if (recordType == fourCC("MGEF") && subRecordType == fourCC("DATA"))
        {
            // TES4 writes abbreviated 24-byte built-in effects as well as
            // progressively extended 28-68 byte revisions. Missing tail
            // fields have no implied references.
            if (!MagicLayout::validEffectSize(data.size()))
                throw std::runtime_error(
                    "Invalid TES4 MGEF/DATA payload size " + std::to_string(data.size()));
            std::vector<std::size_t> result;
            const std::uint32_t flags = uint32(data, 0);
            if (MagicLayout::hasAssociatedForm(flags))
                result.push_back(MagicLayout::AssociatedData);
            for (const std::size_t offset : MagicLayout::OptionalForms)
                if (offset + 4 <= data.size())
                    result.push_back(offset);
            return result;
        }
        return {};
    }
}
