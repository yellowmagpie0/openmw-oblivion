#include <apps/openmw/session.hpp>
#include <gtest/gtest.h>

TEST(GameSession, SelectsStartupAndTimePolicyTogether)
{
    ESM::GameProfileSelector selector;
    const auto session = OMW::makeSession(selector.observe(ESM::Format::Tes4, "Game.esm"));
    EXPECT_TRUE(session->controlsFrameTime());
    EXPECT_FALSE(session->useGameStrings());
    EXPECT_EQ(session->defaults().at({ "Post Processing", "chain" }), "oblivionhdr");
}

TEST(GameSession, DefaultSessionKeepsMorrowindSettings)
{
    const auto session = OMW::makeSession(ESM::GameProfile::Morrowind);
    EXPECT_FALSE(session->controlsFrameTime());
    EXPECT_TRUE(session->useGameStrings());
    EXPECT_TRUE(session->defaults().empty());
}
