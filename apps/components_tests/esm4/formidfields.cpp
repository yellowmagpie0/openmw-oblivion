#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

#include <components/esm/fourcc.hpp>
#include <components/esm4/formidfields.hpp>

namespace
{
    void put(std::vector<std::uint8_t>& data, std::size_t offset, std::uint32_t value)
    {
        for (unsigned i = 0; i < 4; ++i)
            data.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
    }
}

TEST(Tes4FormIdFieldsTest, FindsPackedConditionReferencesByFunctionSignature)
{
    std::vector<std::uint8_t> data(24);
    data[0] = 4; // comparison value is a global
    data[8] = 60; // GetFactionRankDifference: two FormID parameters

    EXPECT_EQ(ESM4::findFormIdOffsets(ESM::fourCC("PACK"), ESM::fourCC("CTDA"), data),
        (std::vector<std::size_t>{ 4, 12, 16 }));

    data[0] = 0;
    data[8] = 59; // GetStageDone: quest plus numeric stage
    EXPECT_EQ(ESM4::findFormIdOffsets(ESM::fourCC("QUST"), ESM::fourCC("CTDA"), data),
        (std::vector<std::size_t>{ 12 }));

    put(data, 8, 310); // GetInWorldspace on a quest target in SE04Shell and SE06
    put(data, 12, 0x122e5); // SENSPalace
    EXPECT_EQ(ESM4::findFormIdOffsets(ESM::fourCC("QUST"), ESM::fourCC("CTDA"), data),
        (std::vector<std::size_t>{ 12 }));
}

TEST(Tes4FormIdFieldsTest, DoesNotMisclassifyNumericConditionParameters)
{
    std::vector<std::uint8_t> data(20);
    data[8] = 14; // GetActorValue
    EXPECT_TRUE(ESM4::findFormIdOffsets(ESM::fourCC("INFO"), ESM::fourCC("CTDT"), data).empty());
}

TEST(Tes4FormIdFieldsTest, FindsOfficialLosslessRecordLayouts)
{
    EXPECT_EQ(ESM4::findFormIdOffsets(
                  ESM::fourCC("CLMT"), ESM::fourCC("WLST"), std::vector<std::uint8_t>(16)),
        (std::vector<std::size_t>{ 0, 8 }));
    EXPECT_EQ(ESM4::findFormIdOffsets(
                  ESM::fourCC("LVSP"), ESM::fourCC("LVLO"), std::vector<std::uint8_t>(24)),
        (std::vector<std::size_t>{ 4, 16 }));
    EXPECT_EQ(ESM4::findFormIdOffsets(
                  ESM::fourCC("WATR"), ESM::fourCC("GNAM"), std::vector<std::uint8_t>(12)),
        (std::vector<std::size_t>{ 0, 4, 8 }));
    EXPECT_EQ(ESM4::findFormIdOffsets(
                  ESM::fourCC("REGN"), ESM::fourCC("RDOT"), std::vector<std::uint8_t>(104)),
        (std::vector<std::size_t>{ 0, 52 }));
}

TEST(Tes4FormIdFieldsTest, AppliesMagicEffectUnionFlags)
{
    std::vector<std::uint8_t> data(68);
    EXPECT_EQ(ESM4::findFormIdOffsets(ESM::fourCC("MGEF"), ESM::fourCC("DATA"), data),
        (std::vector<std::size_t>{ 24, 32, 36, 40, 44, 48, 52 }));
    put(data, 0, 1u << 16);
    EXPECT_EQ(ESM4::findFormIdOffsets(ESM::fourCC("MGEF"), ESM::fourCC("DATA"), data),
        (std::vector<std::size_t>{ 8, 24, 32, 36, 40, 44, 48, 52 }));
}

TEST(Tes4FormIdFieldsTest, RejectsMalformedKnownLayouts)
{
    EXPECT_THROW(ESM4::findFormIdOffsets(
                     ESM::fourCC("MGEF"), ESM::fourCC("DATA"), std::vector<std::uint8_t>(22)),
        std::runtime_error);
    EXPECT_THROW(ESM4::findFormIdOffsets(
                     ESM::fourCC("REGN"), ESM::fourCC("RDOT"), std::vector<std::uint8_t>(3)),
        std::runtime_error);
    EXPECT_THROW(ESM4::findFormIdOffsets(
                     ESM::fourCC("INFO"), ESM::fourCC("CTDA"), std::vector<std::uint8_t>(19)),
        std::runtime_error);
}

TEST(Tes4FormIdFieldsTest, MagicEffectRevisionsExposeOnlyCompleteReferences)
{
    for (unsigned size = 0; size <= 72; ++size)
    {
        SCOPED_TRACE(size);
        std::vector<std::uint8_t> data(size);
        const auto offsets = [&] { return ESM4::findFormIdOffsets(ESM::fourCC("MGEF"), ESM::fourCC("DATA"), data); };
        if (size < 24 || size > 68 || size % 4 != 0)
        {
            EXPECT_THROW(offsets(), std::runtime_error);
            continue;
        }
        std::vector<std::size_t> expected;
        for (unsigned offset : {24, 32, 36, 40, 44, 48, 52})
            if (offset < size)
                expected.push_back(offset);
        EXPECT_EQ(offsets(), expected);
        expected.insert(expected.begin(), 8);
        for (auto bit : {16, 17, 18})
        {
            put(data, 0, 1u << bit);
            EXPECT_EQ(offsets(), expected);
        }
    }
}

TEST(Tes4FormIdFieldsTest, EveryNativeAndExtendedConditionKeepsItsRelocationSignature)
{
    std::array<unsigned, 65536> expected{};
    for (unsigned id : { 1, 27, 32, 42, 43, 44, 45, 47, 53, 56, 58, 59, 66, 67, 68, 69, 71, 72, 73, 74, 76, 79,
            84, 99, 122, 129, 130, 132, 136, 149, 161, 162, 163, 172, 180, 182, 193, 195, 197, 199, 201, 214,
            223, 224, 228, 246, 278, 288, 310, 1107, 1122, 2213, 2214, 2215, 2216, 2217, 2218, 2219, 2220, 2221, 2222,
            2223, 2224, 2225, 2226, 2227, 2228, 2229, 2230, 2231, 2232, 2233 })
        expected[id] = 1;
    for (unsigned id : { 60, 230, 280 })
        expected[id] = 3;
    expected[1124] = 2;
    for (unsigned id = 0; id < expected.size(); ++id)
        EXPECT_EQ(ESM4::conditionParameterFormIdMask(id), expected[id]) << id;
    EXPECT_EQ(ESM4::conditionParameterFormIdMask(65536 + 68), 0);
}

TEST(Tes4FormIdFieldsTest, ExplicitRunOnAddsAReferenceOnlyWhenPresent)
{
    std::vector<std::uint8_t> bytes(28);
    const auto offsets = [&] {
        return ESM4::findFormIdOffsets(ESM::fourCC("INFO"), ESM::fourCC("CTDA"), bytes);
    };
    EXPECT_TRUE(offsets().empty());
    put(bytes, 24, 0x1234);
    EXPECT_EQ(offsets(), (std::vector<std::size_t>{ 24 }));
}

TEST(Tes4FormIdFieldsTest, RepeatedEntriesAndPartialStrides)
{
    const auto positions = [](unsigned record, unsigned field, unsigned bytes) {
        return ESM4::findFormIdOffsets(record, field, std::vector<std::uint8_t>(bytes));
    };
    for (const auto& [record, field] : { std::pair{ ESM::fourCC("WTHR"), ESM::fourCC("SNAM") },
             std::pair{ ESM::fourCC("REGN"), ESM::fourCC("RDGS") },
             std::pair{ ESM::fourCC("REGN"), ESM::fourCC("RDWT") } })
    {
        EXPECT_EQ(positions(record, field, 16), (std::vector<std::size_t>{ 0, 8 }));
        EXPECT_THROW(positions(record, field, 15), std::runtime_error);
    }
    EXPECT_EQ(positions(ESM::fourCC("LSCR"), ESM::fourCC("LNAM"), 24),
        (std::vector<std::size_t>{ 0, 4, 12, 16 }));
    EXPECT_EQ(positions(ESM::fourCC("WATR"), ESM::fourCC("GNAM"), 24),
        (std::vector<std::size_t>{ 0, 4, 8, 12, 16, 20 }));
    EXPECT_EQ(positions(ESM::fourCC("REGN"), ESM::fourCC("RDOT"), 12), (std::vector<std::size_t>{ 0 }));
}
