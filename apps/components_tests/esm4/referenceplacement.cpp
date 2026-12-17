#include <cmath>
#include <games/oblivion/rules/referenceplacement.hpp>

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <limits>

namespace
{
    TEST(ESM4ReferencePlacement, ComposesAxesAndPreservesSeparateScale)
    {
        struct Case
        {
            Nif::NativeTransformPrecision mPrecision;
            std::array<unsigned, 3> mAngles;
            unsigned mScale;
            unsigned mExpectedScale;
        };
        const std::array<Case, 10> cases{{
            {Nif::NativeTransformPrecision::Single, {0x0u, 0x0u, 0x0u}, 0x3f2147aeu, 0x3f2147aeu},
            {Nif::NativeTransformPrecision::Double, {0x0u, 0x0u, 0x0u}, 0xbfb0a3d7u, 0x3fb0a3d7u},
            {Nif::NativeTransformPrecision::Double, {0x0u, 0x0u, 0x0u}, 0x3f2147aeu, 0x3f2147aeu},
            {Nif::NativeTransformPrecision::Single, {0xc131b654u, 0xc10c18b9u, 0xc1084ebfu}, 0x3f800000u, 0x3f800000u},
            {Nif::NativeTransformPrecision::Double, {0xc131b654u, 0xc10c18b9u, 0xc1084ebfu}, 0xbfb0a3d7u, 0x3fb0a3d7u},
            {Nif::NativeTransformPrecision::Single, {0xc3ccad2du, 0x1069bfb8u, 0x4b3635ccu}, 0x40000000u, 0x40000000u},
            {Nif::NativeTransformPrecision::Double, {0xc3ccad2du, 0x1069bfb8u, 0x4b3635ccu}, 0x3f800000u, 0x3f800000u},
            {Nif::NativeTransformPrecision::Single, {0x4a51e5du, 0x4b312a71u, 0xd365f5eu}, 0x3f2147aeu, 0x3f2147aeu},
            {Nif::NativeTransformPrecision::Single, {0x0u, 0x0u, 0x80000000u}, 0x0u, 0x0u},
            {Nif::NativeTransformPrecision::Single, {0x0u, 0x0u, 0xdeffffffu}, 0x7f7fffffu, 0x7f7fffffu},
        }};
        for (std::size_t index = 0; index < cases.size(); ++index)
        {
            SCOPED_TRACE(index);
            const auto& row = cases[index];
            ESM::Position position{};
            for (unsigned i = 0; i < 3; ++i) position.rot[i] = std::bit_cast<float>(row.mAngles[i]);
            position.pos[0] = -0.f;
            position.pos[1] = std::numeric_limits<float>::denorm_min();
            position.pos[2] = std::numeric_limits<float>::max();
            const auto result = ESM4::referencePlacementRoot(position, std::bit_cast<float>(row.mScale), row.mPrecision);
            ASSERT_TRUE(result);
            const double x = position.rot[0], y = position.rot[1], z = position.rot[2];
            const double cx = std::cos(x), cy = std::cos(y), cz = std::cos(z);
            const double sx = std::sin(x), sy = std::sin(y), sz = std::sin(z);
            // Expanded X-Y-Z rotation, independent of the transform composition helper.
            const std::array<double, 9> expected{
                cy * cz, cy * sz, -sy,
                sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy,
                cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy
            };
            for (unsigned i = 0; i < expected.size(); ++i)
                EXPECT_NEAR(result->mRotation.mValues[i / 3][i % 3], expected[i], 1e-6);
            for (unsigned i = 0; i < 3; ++i)
            {
                EXPECT_EQ(std::bit_cast<unsigned>(result->mTranslation[i]), std::bit_cast<unsigned>(position.pos[i]));
                EXPECT_EQ(std::bit_cast<unsigned>(position.rot[i]), row.mAngles[i]);
            }
            EXPECT_EQ(std::bit_cast<unsigned>(result->mScale), row.mExpectedScale);
            if (row.mPrecision == Nif::NativeTransformPrecision::Single)
            {
                const auto live = ESM4::referencePlacementRoot(position, std::bit_cast<float>(row.mScale));
                ASSERT_TRUE(live);
                for (unsigned i = 0; i < 9; ++i)
                    EXPECT_EQ(live->mRotation.mValues[i / 3][i % 3], result->mRotation.mValues[i / 3][i % 3]);
            }
        }
    }

    TEST(ESM4ReferencePlacement, RejectsNonfiniteConsumedFieldsUnknownPrecisionAndNativeTrigRange)
    {
        ESM::Position position{};
        EXPECT_FALSE(ESM4::referencePlacementRoot(position, 1, static_cast<Nif::NativeTransformPrecision>(99)));
        for (const float value : {std::numeric_limits<float>::quiet_NaN(),
                std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
        {
            EXPECT_FALSE(ESM4::referencePlacementRoot(position, value));
            for (unsigned i = 0; i < 3; ++i)
            {
                position.pos[i] = value;
                EXPECT_FALSE(ESM4::referencePlacementRoot(position, 1));
                position.pos[i] = 0;
                position.rot[i] = value;
                EXPECT_FALSE(ESM4::referencePlacementRoot(position, 1));
                position.rot[i] = 0;
            }
        }
        for (float value : {-0x1p63f, 0x1p63f, std::numeric_limits<float>::max()})
            for (float& angle : position.rot)
            {
                angle = value;
                EXPECT_FALSE(ESM4::referencePlacementRoot(position, 1));
                angle = 0;
            }
    }
}
