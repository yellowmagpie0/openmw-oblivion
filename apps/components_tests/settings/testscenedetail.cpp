#include <components/settings/scenedetail.hpp>

#include <gtest/gtest.h>

namespace
{
    TEST(SceneDetail, FullDetailUsesCameraAndLowDetailKeepsObjectsWithinReach)
    {
        using Settings::SceneDetail;
        EXPECT_EQ(SceneDetail::distance(-1, 8192), 512);
        EXPECT_EQ(SceneDetail::distance(0, 8192), 512);
        EXPECT_EQ(SceneDetail::distance(50, 8192), 4352);
        EXPECT_EQ(SceneDetail::distance(50, 256), 512);
        EXPECT_EQ(SceneDetail::distance(100, 8192), 0);
        EXPECT_EQ(SceneDetail::distance(150, 8192), 0);
    }

    TEST(SceneDetail, ProfileLifetimeDoesNotLeakIntoNextSession)
    {
        using Settings::SceneDetail;
        ASSERT_EQ(SceneDetail::active(), nullptr);
        {
            SceneDetail options;
            options.mTextureMip = 2;
            options.mActorDistance = 2048;
            options.install();
            ASSERT_EQ(SceneDetail::active(), &options);
            EXPECT_EQ(SceneDetail::active()->mTextureMip.load(), 2);
            EXPECT_EQ(SceneDetail::active()->mActorDistance.load(), 2048);
            EXPECT_EQ(SceneDetail::active()->mItemDistance.load(), 0);
        }
        EXPECT_EQ(SceneDetail::active(), nullptr);
    }
}
