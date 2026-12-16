#include <apps/openmw/mwsound/constants.hpp>
#include <components/testing/util.hpp>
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

TEST(GameSession, SharedMusicFilesDoNotSelectGameRules)
{
    const auto both = TestingOpenMW::createTestVFS({
        { VFS::Path::Normalized("music/special/tes4title.mp3"), nullptr },
        { VFS::Path::Normalized("music/special/morrowind title.mp3"), nullptr },
    });
    const auto base = OMW::makeSession(ESM::GameProfile::Morrowind);
    const auto game = OMW::makeSession(ESM::GameProfile::Oblivion);
    const auto defaults = base->audio(*both);
    EXPECT_EQ(defaults.mTitle, MWSound::titleMusic);
    EXPECT_EQ(defaults.mPlaylist, nullptr);
    const auto selected = game->audio(*both);
    EXPECT_EQ(selected.mTitle, VFS::Path::NormalizedView("music/special/tes4title.mp3"));
    EXPECT_NE(selected.mPlaylist, nullptr);

    const auto fallback = TestingOpenMW::createTestVFS({
        { VFS::Path::Normalized("music/special/morrowind title.mp3"), nullptr },
    });
    EXPECT_EQ(game->audio(*fallback).mTitle, MWSound::titleMusic);
    EXPECT_EQ(game->audio(*fallback).mPlaylist, nullptr);
}
