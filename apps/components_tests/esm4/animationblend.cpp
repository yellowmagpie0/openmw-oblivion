#include <components/esm4/animationblend.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>

#include <boost/property_tree/json_parser.hpp>
#include <gtest/gtest.h>

#include <bit>
#include <filesystem>
#include <limits>

namespace
{
    using Bits = std::array<std::uint32_t, 8>;
    ESM4::SequenceBlendPose pose(const Bits& bits)
    {
        const auto value = [&](unsigned i) { return std::bit_cast<float>(bits[i]); };
        ESM4::SequenceBlendPose result;
        if (bits[0] != 0xff7fffffu) result.mTranslation = {value(0), value(1), value(2)};
        if (bits[4] != 0xff7fffffu) result.mRotation = {value(3), value(4), value(5), value(6)};
        if (bits[7] != 0xff7fffffu) result.mScale = value(7);
        return result;
    }

    Bits bits(const boost::property_tree::ptree& values)
    {
        Bits result{};
        unsigned i = 0;
        for (const auto& value : values) result.at(i++) = value.second.get_value<std::uint32_t>();
        if (i != result.size()) throw std::runtime_error("invalid native blend expectation fixture");
        return result;
    }
}

TEST(ESM4NativeAnimationBlend, OriginalManagerActivationAndRetirementEaseBits)
{
    boost::property_tree::ptree document;
    boost::property_tree::read_json((std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR)
        / "scripts/data/oblivion_compat/m15_native_sequence_ease_expected.json").string(), document);
    unsigned cases = 0;
    for (const auto& row : document.get_child("cases"))
    {
        const auto& value = row.second;
        const auto input = [&](const char* key) { return std::bit_cast<float>(value.get<std::uint32_t>(key)); };
        const float actual = ESM4::sequenceBlendEase(input("clock_bits"), input("start_bits"),
            input("end_bits"), value.get<bool>("retiring"));
        EXPECT_EQ(std::bit_cast<std::uint32_t>(actual), value.get<std::uint32_t>("expected_ease_bits"))
            << value.get<unsigned>("original_context") << ':' << value.get<unsigned>("original_sample");
        ++cases;
    }
    EXPECT_GT(cases, 0u);
    EXPECT_EQ(ESM4::sequenceBlendEase(1, 1, 1, true), 0);
    EXPECT_EQ(ESM4::sequenceBlendEase(1, 1, 1, false), 1);
    EXPECT_THROW(ESM4::sequenceBlendEase(0, 2, 1, false), std::invalid_argument);
    EXPECT_THROW(ESM4::sequenceBlendEase(std::numeric_limits<float>::infinity(), 0, 1, true), std::invalid_argument);
}

TEST(ESM4NativeAnimationBlend, OriginalSlotNormalizationAndTransformBits)
{
    boost::property_tree::ptree document;
    boost::property_tree::read_json((std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR)
        / "scripts/data/oblivion_compat/m15_native_sequence_blend_expected.json").string(), document);
    unsigned cases = 0;
    for (const auto& entry : document.get_child("cases"))
    {
        const auto& test = entry.second;
        SCOPED_TRACE(test.get<std::string>("name"));
        std::vector<ESM4::SequenceBlendWeight> slots;
        std::vector<ESM4::SequenceBlendPose> poses;
        for (const auto& row : test.get_child("slots"))
        {
            const auto& slot = row.second;
            slots.push_back({slot.get<float>("weight"), slot.get<float>("ease"),
                static_cast<std::uint8_t>(slot.get<unsigned>("priority"))});
            poses.push_back(pose(bits(slot.get_child("pose_bits"))));
        }
        const auto weights = ESM4::normalizeSequenceBlendWeights(slots,
            test.get<float>("threshold"), test.get<bool>("only_highest"));
        unsigned i = 0;
        for (const auto& expected : test.get_child("expected_weight_bits"))
            EXPECT_EQ(std::bit_cast<std::uint32_t>(weights.at(i++)), expected.second.get_value<std::uint32_t>());
        EXPECT_EQ(i, weights.size());
        const auto actual = ESM4::blendSequenceTransforms(poses, weights);
        const auto expected = pose(bits(test.get_child("expected_pose_bits")));
        ASSERT_EQ(actual.mTranslation.has_value(), expected.mTranslation.has_value());
        ASSERT_EQ(actual.mRotation.has_value(), expected.mRotation.has_value());
        ASSERT_EQ(actual.mScale.has_value(), expected.mScale.has_value());
        if (actual.mTranslation)
        {
            for (i = 0; i < 3; ++i)
            {
                EXPECT_EQ(std::bit_cast<std::uint32_t>((*actual.mTranslation)[i]),
                    std::bit_cast<std::uint32_t>((*expected.mTranslation)[i]));
            }
        }
        if (actual.mRotation)
        {
            for (i = 0; i < 4; ++i)
            {
                EXPECT_EQ(std::bit_cast<std::uint32_t>((*actual.mRotation)[i]),
                    std::bit_cast<std::uint32_t>((*expected.mRotation)[i]));
            }
        }
        if (actual.mScale)
        {
            EXPECT_EQ(std::bit_cast<std::uint32_t>(*actual.mScale), std::bit_cast<std::uint32_t>(*expected.mScale));
        }
        EXPECT_EQ(bool(actual.mTranslation || actual.mRotation || actual.mScale), test.get<bool>("expected_valid"));
        ++cases;
    }
    EXPECT_EQ(cases, 18u);
}

TEST(ESM4NativeAnimationBlend, RejectsMalformedFramesBeforeComposition)
{
    std::array<ESM4::SequenceBlendWeight, 2> slots{};
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (float value : {-1.f, nan, std::numeric_limits<float>::infinity()})
    {
        EXPECT_THROW(ESM4::normalizeSequenceBlendWeights(slots, value), std::invalid_argument);
        auto bad = slots; bad[0].mWeight = value;
        EXPECT_THROW(ESM4::normalizeSequenceBlendWeights(bad), std::invalid_argument);
    }
    slots[0].mEase = 1.01f;
    EXPECT_THROW(ESM4::normalizeSequenceBlendWeights(slots), std::invalid_argument);
    EXPECT_THROW(ESM4::normalizeSequenceBlendWeights(std::vector<ESM4::SequenceBlendWeight>(256)), std::invalid_argument);
    std::array<ESM4::SequenceBlendPose, 2> poses{};
    const std::array<float, 2> weights{.5f, .5f};
    poses[0].mRotation = {0, 0, 0, 0};
    EXPECT_THROW(ESM4::blendSequenceTransforms(poses, weights), std::invalid_argument);
    poses[0].mRotation.reset(); poses[0].mTranslation = {nan, 0, 0};
    EXPECT_THROW(ESM4::blendSequenceTransforms(poses, weights), std::invalid_argument);
    EXPECT_THROW(ESM4::blendSequenceTransforms(poses, {}), std::invalid_argument);
    EXPECT_TRUE(ESM4::normalizeSequenceBlendWeights({}).empty());
    EXPECT_EQ(ESM4::blendSequenceTransforms({}, {}), ESM4::SequenceBlendPose{});
}

TEST(ESM4NativeAnimationBlend, OriginalCapturedLocalRotationBits)
{
    boost::property_tree::ptree document;
    boost::property_tree::read_json((std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR)
        / "scripts/data/oblivion_compat/m15_native_pose_snapshot_expected.json").string(), document);
    unsigned count = 0;
    for (const auto& row : document.get_child("rotations"))
    {
        std::array<float, 9> matrix{};
        unsigned i = 0;
        for (const auto& value : row.second.get_child("matrix_bits"))
            matrix.at(i++) = std::bit_cast<float>(value.second.get_value<std::uint32_t>());
        const auto actual = ESM4::captureSequenceRotation(matrix);
        i = 0;
        for (const auto& value : row.second.get_child("quaternion_bits"))
        {
            EXPECT_EQ(std::bit_cast<std::uint32_t>(actual.at(i++)), value.second.get_value<std::uint32_t>())
                << row.second.get<std::string>("label");
        }
        ++count;
    }
    EXPECT_EQ(count, 80u);
    std::array<float, 9> invalid{};
    invalid[0] = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(ESM4::captureSequenceRotation(invalid), std::invalid_argument);
}

TEST(ESM4NativeAnimationBlend, OriginalPoseTransitionDestinationTimingBits)
{
    boost::property_tree::ptree document;
    boost::property_tree::read_json((std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR)
        / "scripts/data/oblivion_compat/m15_native_pose_snapshot_expected.json").string(), document);
    unsigned count = 0;
    for (const auto& row : document.get_child("transitions"))
    {
        const auto& context = row.second.get_child("context");
        ESM4::MeleeSequenceTiming timing;
        timing.mEasing = true;
        timing.mEaseEnd = std::max(context.get<float>("duration"), 1e-4f);
        const float frequency = context.get<float>("frequency");
        std::optional<float> frame = static_cast<float>(double(context.get<float>("destination")) / frequency);
        for (const auto& sample : row.second.get_child("samples"))
        {
            timing = ESM4::updateMeleeSequenceTiming(timing, sample.second.get<float>("clock"), frequency,
                context.get<float>("begin"), 2, frame);
            if (!timing.mEasing) frame.reset();
            std::array<std::uint32_t, 6> expected{};
            unsigned i = 0;
            for (const auto& value : sample.second.get_child("target_timing_bits"))
                expected.at(i++) = value.second.get_value<std::uint32_t>();
            EXPECT_EQ(std::bit_cast<std::uint32_t>(*timing.mOffset), expected[0]);
            EXPECT_EQ(std::bit_cast<std::uint32_t>(*timing.mEaseStart), expected[1]);
            EXPECT_EQ(std::bit_cast<std::uint32_t>(timing.mEaseEnd), expected[2]);
            EXPECT_EQ(std::bit_cast<std::uint32_t>(*timing.mLastInput), expected[4]);
            EXPECT_EQ(std::bit_cast<std::uint32_t>(timing.mOutputTime), expected[5]);
            ++count;
        }
    }
    EXPECT_EQ(count, 448u);
    EXPECT_THROW(ESM4::updateMeleeSequenceTiming({}, 0, 1, 0, 1, 0), std::invalid_argument);
}

TEST(ESM4NativeAnimationBlend, OriginalPlayerOwnedPoseCapturesAndBlendsAcrossCumulativeClockEnd)
{
    boost::property_tree::ptree document;
    boost::property_tree::read_json((std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR)
        / "scripts/data/oblivion_compat/m15_native_player_owned_pose_expected.json").string(), document);
    unsigned cases = 0, samples = 0;
    for (const auto& row : document.get_child("cases"))
    {
        const auto& value = row.second;
        const std::array<ESM4::SequenceBlendPose, 2> poses{
            pose(bits(value.get_child("captured_pose_bits"))), pose(bits(value.get_child("authored_pose_bits")))};
        const float start = value.get<float>("clock");
        const float end = static_cast<float>(double(start) + .1f);
        for (const auto& sample : value.get_child("samples"))
        {
            SCOPED_TRACE(::testing::Message() << value.get<std::string>("view") << ',' << start << ','
                << sample.second.get<float>("elapsed"));
            const float clock = sample.second.get<float>("clock");
            const bool easing = sample.second.get<unsigned>("target_state") == 5;
            const float incoming = ESM4::sequenceBlendEase(clock, start, end, false);
            const float outgoing = ESM4::sequenceBlendEase(clock, start, end, true);
            const std::array<ESM4::SequenceBlendWeight, 2> slots{{{1, outgoing, 9}, {1, incoming, 9}}};
            const auto weights = ESM4::normalizeSequenceBlendWeights(slots, 0, false);
            // The inactive snapshot slot is removed at state1. Before then a
            // zero-weight incoming slot still triggers native quaternion normalization.
            const auto result = easing ? ESM4::blendSequenceTransforms(poses, weights) : poses[1];
            const auto expected = bits(sample.second.get_child("output_bits"));
            ASSERT_TRUE(result.mTranslation); ASSERT_TRUE(result.mRotation); ASSERT_TRUE(result.mScale);
            for (unsigned i = 0; i < 3; ++i)
                EXPECT_EQ(std::bit_cast<std::uint32_t>((*result.mTranslation)[i]), expected[i]);
            for (unsigned i = 0; i < 4; ++i)
                EXPECT_EQ(std::bit_cast<std::uint32_t>((*result.mRotation)[i]), expected[i + 3]);
            EXPECT_EQ(std::bit_cast<std::uint32_t>(*result.mScale), expected[7]);
            ++samples;
        }
        ++cases;
    }
    EXPECT_EQ(cases, 8u); EXPECT_EQ(samples, 56u);
}
