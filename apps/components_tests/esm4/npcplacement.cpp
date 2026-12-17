#include <cmath>
#include <games/oblivion/rules/npcplacement.hpp>
#include <gtest/gtest.h>
#include <array>
#include <bit>
#include <limits>

namespace
{
    struct OriginalPlacement
    {
        float mYaw, mScale;
        std::optional<ESM4::NpcPlacementMorphology> mMorphology;
        unsigned mExpectedScale;
    };
    const std::array<OriginalPlacement, 21> original{{
        {0x0.0p+0f, 0x0.0p+0f, std::nullopt, 0x0u},
        {0x1.3333340000000p-2f, 0x0.0p+0f, std::nullopt, 0x0u},
        {0x1.921fb60000000p+1f, -0x1.0000000000000p+1f, std::nullopt, 0x40000000u},
        {0x0.0p+0f, 0x1.0000000000000p-2f, ESM4::NpcPlacementMorphology{0x1.0000000000000p+0f, 0x1.0000000000000p+0f}, 0x3e800000u},
        {0x1.3333340000000p-2f, 0x1.0000000000000p+0f, ESM4::NpcPlacementMorphology{0x1.0000000000000p+0f, 0x1.0000000000000p+0f}, 0x3f800000u},
        {0x0.0p+0f, 0x0.0p+0f, ESM4::NpcPlacementMorphology{0x1.999999999999ap-1f, 0x1.3333333333333p+0f}, 0x0u},
        {0x1.921fb60000000p+1f, -0x1.0000000000000p+1f, ESM4::NpcPlacementMorphology{0x1.999999999999ap-1f, 0x1.3333333333333p+0f}, 0x40000000u},
        {0x0.0p+0f, 0x1.0000000000000p-2f, ESM4::NpcPlacementMorphology{0x1.2000000000000p+0f, 0x1.c000000000000p-1f}, 0x3e800000u},
        {0x0.0p+0f, 0x1.0000000000000p+0f, ESM4::NpcPlacementMorphology{0x0.0p+0f, 0x0.0p+0f}, 0x3f800000u},
        {0x1.921fb60000000p+1f, 0x1.0000000000000p-2f, ESM4::NpcPlacementMorphology{0x0.0p+0f, 0x0.0p+0f}, 0x3e800000u},
        {0x0.0p+0f, 0x1.0000000000000p+1f, ESM4::NpcPlacementMorphology{-0x1.0000000000000p-1f, 0x1.0000000000000p+1f}, 0x40000000u},
        {0x0.0p+0f, 0x1.0000000000000p+1f, ESM4::NpcPlacementMorphology{0x1.0000000000000p+1f, -0x1.0000000000000p-1f}, 0x40000000u},
        {0x0.0p+0f, 0x1.0000000000000p+0f, std::nullopt, 0x3f800000u},
        {0x0.0p+0f, 0x1.0000000000000p-2f, ESM4::NpcPlacementMorphology{0x1.0000000000000p+0f, 0x1.0000000000000p+0f}, 0x3e800000u},
        {0x0.0p+0f, 0x1.0000000000000p+1f, ESM4::NpcPlacementMorphology{0x1.2000000000000p+0f, 0x1.c000000000000p-1f}, 0x40000000u},
        {0x1.921fb40000000p+3f, 0x1.c000000000000p+2f, ESM4::NpcPlacementMorphology{-0x1.0000000000000p-1f, 0x1.0000000000000p+1f}, 0x40e00000u},
        {0x1.c6bf520000000p+49f, 0x1.0000000000000p+0f, std::nullopt, 0x3f800000u},
        {0x1.bc16d60000000p+59f, 0x1.0000000000000p+0f, std::nullopt, 0x3f800000u},
        {-0x1.74ca1c0000000p+51f, 0x1.0000000000000p+1f, std::nullopt, 0x40000000u},
        {0x1.598aa00000000p+49f, -0x0.0p+0f, std::nullopt, 0x0u},
        {0x1.b727ba0000000p-121f, -0x0.0p+0f, ESM4::NpcPlacementMorphology{0x1.0000000000000p+1f, -0x1.0000000000000p-1f}, 0x0u},
    }};

    TEST(ESM4CreaturePlacement, MatchesOriginalActorYawAndStoredBaseScaleProduct)
    {
        struct OriginalCreaturePlacement
        {
            float mYaw, mReferenceScale, mBaseScale;
            unsigned mControlWord;
            std::array<unsigned, 9> mMatrix;
            unsigned mScale;
            bool mFinite;
        };
        constexpr OriginalCreaturePlacement originalCreature[]{
#include "creatureplacement_expected.inc"
        };
        for (const auto& sample : originalCreature)
        {
            SCOPED_TRACE(sample.mControlWord);
            SCOPED_TRACE(sample.mReferenceScale);
            SCOPED_TRACE(sample.mBaseScale);
            ESM::Position position{};
            position.pos[0] = 12.25f; position.pos[1] = -9.5f; position.pos[2] = 1001.125f;
            position.rot[0] = .7f; position.rot[1] = -.9f; position.rot[2] = sample.mYaw;
            const auto precision = sample.mControlWord == 0x7f ? Nif::NativeTransformPrecision::Single
                                                             : Nif::NativeTransformPrecision::Double;
            const auto result = ESM4::creaturePlacementRoot(
                position, sample.mReferenceScale, sample.mBaseScale, precision);
            ASSERT_EQ(result.has_value(), sample.mFinite);
            if (!result) continue;
            EXPECT_EQ(std::bit_cast<unsigned>(result->mScale), sample.mScale);
            EXPECT_EQ(result->mTranslation, position.asVec3());
            for (unsigned row = 0; row < 3; ++row)
                for (unsigned column = 0; column < 3; ++column)
                    EXPECT_EQ(std::bit_cast<unsigned>(result->mRotation.mValues[row][column]),
                        sample.mMatrix[row * 3 + column]);
        }
        for (float invalid : {std::numeric_limits<float>::infinity(),
                 -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        {
            EXPECT_FALSE(ESM4::creaturePlacementScale(invalid, 1));
            EXPECT_FALSE(ESM4::creaturePlacementScale(1, invalid));
        }
        EXPECT_FALSE(ESM4::creaturePlacementScale(1, 1, static_cast<Nif::NativeTransformPrecision>(99)));
    }

    TEST(ESM4NpcPlacement, ActorRootPreservesSeparateScaleAndMorphology)
    {
        for (const auto& sample : original)
        {
            ESM::Position position{};
            position.pos[0] = 12.25f; position.pos[1] = -9.5f; position.pos[2] = 1001.125f;
            position.rot[0] = .7f; position.rot[1] = -.9f; position.rot[2] = sample.mYaw;
            const auto result = ESM4::npcPlacementRoot(position, sample.mScale, sample.mMorphology);
            ASSERT_TRUE(result);
            EXPECT_EQ(std::bit_cast<unsigned>(result->mScale), sample.mExpectedScale);
            EXPECT_EQ(result->mTranslation, position.asVec3());
            const double yaw = sample.mYaw;
            const float width = sample.mMorphology ? sample.mMorphology->mWeight : 1.f;
            const float height = sample.mMorphology ? sample.mMorphology->mHeight : 1.f;
            const double c = std::cos(yaw) * width, s = std::sin(yaw) * width;
            const std::array<double, 9> expected{c, s, 0, -s, c, 0, 0, 0, height};
            for (unsigned i = 0; i < expected.size(); ++i)
                EXPECT_NEAR(result->mRotation.mValues[i / 3][i % 3], expected[i], 1e-6);
            EXPECT_EQ(position.rot[0], .7f); EXPECT_EQ(position.rot[1], -.9f);
        }
    }

    TEST(ESM4NpcPlacement, RejectsNonfiniteConsumedFieldsAndNativeTrigRange)
    {
        ESM::Position position{};
        for (float invalid : {std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::quiet_NaN()})
        {
            EXPECT_FALSE(ESM4::npcPlacementRoot(position, invalid, std::nullopt));
            EXPECT_FALSE(ESM4::npcPlacementRoot(position, 1, ESM4::NpcPlacementMorphology{invalid, 1}));
            EXPECT_FALSE(ESM4::npcPlacementRoot(position, 1, ESM4::NpcPlacementMorphology{1, invalid}));
            position.rot[2] = invalid;
            EXPECT_FALSE(ESM4::npcPlacementRoot(position, 1, std::nullopt)); position.rot[2] = 0;
            for (float& coordinate : position.pos)
            {
                coordinate = invalid; EXPECT_FALSE(ESM4::npcPlacementRoot(position, 1, std::nullopt)); coordinate = 0;
            }
        }
        for (float yaw : {-0x1p63f, 0x1p63f, std::numeric_limits<float>::max()})
        {
            position.rot[2] = yaw;
            EXPECT_FALSE(ESM4::npcPlacementRoot(position, 1, std::nullopt));
        }
        position.rot[2] = 0;
        position.rot[0] = position.rot[1] = std::numeric_limits<float>::quiet_NaN();
        EXPECT_TRUE(ESM4::npcPlacementRoot(position, 0, std::nullopt)); // Native actor root ignores pitch/roll.
    }
}
