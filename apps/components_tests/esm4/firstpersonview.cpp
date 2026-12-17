#include <games/oblivion/rules/locomotiongroups.hpp>
#include <games/oblivion/rules/firstpersonview.hpp>

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <limits>

namespace
{
    struct OriginalSample
    {
        ESM4::FirstPersonRootInput mInput;
        unsigned mFollow;
        std::array<unsigned, 9> mRotation;
        ESM4::FirstPersonViewSettings mSettings{};
    };
    const OriginalSample samples[]{
#include "firstpersonview_expected.inc"
    };

    TEST(ESM4FirstPersonView, MatchesOriginalFullRootRotationAndFollowCache)
    {
        // Deterministic selection from 15,120 independent full-function PC007F
        // observations; high group bits, recovery, overshoot, yaw and both pitches.
        for (const auto& sample : samples)
        {
            const auto result = ESM4::updateFirstPersonRootRotation(sample.mInput);
            ASSERT_TRUE(result);
            EXPECT_EQ(std::bit_cast<unsigned>(result->mFollow), sample.mFollow);
            for (unsigned i = 0; i < 9; ++i)
                EXPECT_EQ(std::bit_cast<unsigned>(result->mRotation.mRotation.mValues[i / 3][i % 3]),
                    sample.mRotation[i]);
        }
    }

    TEST(ESM4FirstPersonView, MatchesOriginalSettingsAndFloatRoundedHeadingWrap)
    {
        const OriginalSample settingsSamples[]{
#include "firstpersonview_settings_expected.inc"
        };
        for (const auto& sample : settingsSamples)
        {
            const auto result = ESM4::updateFirstPersonRootRotation(sample.mInput, sample.mSettings);
            ASSERT_TRUE(result);
            EXPECT_EQ(std::bit_cast<unsigned>(result->mFollow), sample.mFollow);
            for (unsigned i = 0; i < 9; ++i)
                EXPECT_EQ(std::bit_cast<unsigned>(result->mRotation.mRotation.mValues[i / 3][i % 3]),
                    sample.mRotation[i]);
        }
    }

    TEST(ESM4FirstPersonView, RejectsInvalidConsumedInputs)
    {
        using Input = ESM4::FirstPersonRootInput;
        for (float invalid : {std::numeric_limits<float>::infinity(),
                 -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        {
            for (auto field : {&Input::mPreviousFollow, &Input::mElapsed, &Input::mPitch,
                     &Input::mYaw, &Input::mSecondaryYaw})
            {
                Input input;
                input.*field = invalid;
                EXPECT_FALSE(ESM4::updateFirstPersonRootRotation(input));
            }
            EXPECT_FALSE(ESM4::updateFirstPersonRootRotation({}, {invalid, 2.f}));
            EXPECT_FALSE(ESM4::updateFirstPersonRootRotation({}, {.75f, invalid}));
        }
        Input input;
        input.mElapsed = -1.f;
        EXPECT_FALSE(ESM4::updateFirstPersonRootRotation(input));
        EXPECT_FALSE(ESM4::updateFirstPersonRootRotation({}, {.75f, 0.f}));
        EXPECT_FALSE(ESM4::updateFirstPersonRootRotation({}, {.75f, -1.f}));
        for (float angle : {-0x1p63f, 0x1p63f, std::numeric_limits<float>::max()})
        {
            input = {};
            input.mPitch = angle;
            EXPECT_FALSE(ESM4::updateFirstPersonRootRotation(input));
            input = {};
            input.mYaw = angle;
            EXPECT_FALSE(ESM4::updateFirstPersonRootRotation(input));
        }
    }
}

TEST(ESM4FirstPersonGroups, ResolvesPrefixedStemsAndRejectsUnrelatedSlots)
{
    using namespace ESM4::SequenceGroup;
    constexpr auto suffixes = std::to_array<std::string_view>({ "equip", "unequip", "attackbow", "attackleft",
        "attackright", "attackpower", "attackforwardpower", "attackbackpower", "attackleftpower", "attackrightpower" });
    for (std::size_t i = 0; i < suffixes.size(); ++i)
        EXPECT_EQ(firstPersonGroup("onehand" + std::string(suffixes[i])), 17 + i);
    EXPECT_EQ(firstPersonGroup("bowattack"), 19);
    constexpr auto casts = std::to_array<std::string_view>(
        { "castself", "casttouch", "casttarget", "castselfalt", "casttouchalt", "casttargetalt" });
    for (std::size_t i = 0; i < casts.size(); ++i)
        EXPECT_EQ(firstPersonGroup(casts[i]), 34 + i);
    EXPECT_EQ(firstPersonGroup("idle"), 0xffff);
    EXPECT_TRUE(dodgeName(10).empty());
    EXPECT_EQ(dodgeName(11), "dodgeforward");
    EXPECT_EQ(dodgeName(12), "dodgeback");
    EXPECT_EQ(dodgeName(13), "dodgeleft");
    EXPECT_EQ(dodgeName(14), "dodgeright");
    EXPECT_TRUE(dodgeName(15).empty());
}
