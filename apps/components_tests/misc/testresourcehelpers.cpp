#include <games/oblivion/boot/resourcepaths.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/testing/util.hpp>

#include <gtest/gtest.h>

namespace Misc::ResourceHelpers
{
    namespace
    {
        using namespace ::testing;

        constexpr VFS::Path::NormalizedView sound("sound");
        constexpr VFS::Path::NormalizedView textures("textures");
        constexpr VFS::Path::NormalizedView bookart("bookart");
        constexpr VFS::Path::ExtensionView mp3("mp3");
        constexpr VFS::Path::ExtensionView b("b");

        TEST(MiscResourceHelpersCorrectSoundPath, shouldKeepWavExtensionIfExistsInVfs)
        {
            constexpr VFS::Path::NormalizedView path("sound/foo.wav");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({ { path, nullptr } });
            EXPECT_EQ(correctSoundPath(path, *vfs), "sound/foo.wav");
        }

        TEST(MiscResourceHelpersCorrectSoundPath, shouldFallbackToMp3IfWavDoesNotExistInVfs)
        {
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({});
            constexpr VFS::Path::NormalizedView path("sound/foo.wav");
            EXPECT_EQ(correctSoundPath(path, *vfs), "sound/foo.mp3");
        }

        TEST(MiscResourceHelpersCorrectSoundPath, shouldKeepWavExtensionIfBothExistsInVfs)
        {
            constexpr VFS::Path::NormalizedView wavPath("sound/foo.wav");
            constexpr VFS::Path::NormalizedView mp3Path("sound/foo.mp3");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({
                { wavPath, nullptr },
                { mp3Path, nullptr },
            });
            EXPECT_EQ(correctSoundPath(wavPath, *vfs), "sound/foo.wav");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldFallbackToGivenExtensionIfDoesNotExistInVfs)
        {
            constexpr VFS::Path::NormalizedView path("sound/foo.wav");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({});
            EXPECT_EQ(correctResourcePath({ { sound } }, path, *vfs, mp3), "sound/foo.mp3");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldFallbackToGivenExtensionIfBothExistInVfs)
        {
            constexpr VFS::Path::NormalizedView wavPath("sound/foo.wav");
            constexpr VFS::Path::NormalizedView mp3Path("sound/foo.mp3");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({
                { wavPath, nullptr },
                { mp3Path, nullptr },
            });
            EXPECT_EQ(correctResourcePath({ { sound } }, wavPath, *vfs, mp3), "sound/foo.mp3");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldKeepExtensionIfExistInVfs)
        {
            constexpr VFS::Path::NormalizedView wavPath("sound/foo.wav");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({
                { wavPath, nullptr },
            });
            EXPECT_EQ(correctResourcePath({ { sound } }, wavPath, *vfs, mp3), "sound/foo.wav");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldPrefixWithGivenTopDirectory)
        {
            constexpr VFS::Path::NormalizedView path("foo.mp3");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({});
            EXPECT_EQ(correctResourcePath({ { sound } }, path, *vfs, mp3), "sound/foo.mp3");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldChangeTopDirectoryAndKeepExtensionIfOriginalExistInVfs)
        {
            constexpr VFS::Path::NormalizedView path("bookart/foo.a");
            constexpr VFS::Path::NormalizedView aPath("textures/foo.a");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({
                { aPath, nullptr },
            });
            EXPECT_EQ(correctResourcePath({ { textures, bookart } }, path, *vfs, b), "textures/foo.a");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldChangeTopDirectoryAndChangeExtensionIfFallbackExistInVfs)
        {
            constexpr VFS::Path::NormalizedView path("bookart/foo.a");
            constexpr VFS::Path::NormalizedView bPath("textures/foo.b");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({
                { bPath, nullptr },
            });
            EXPECT_EQ(correctResourcePath({ { textures, bookart } }, path, *vfs, b), "textures/foo.b");
        }

        TEST(MiscResourceHelpersCorrectResourcePath, shouldHandlePathEqualToDirectory)
        {
            constexpr VFS::Path::NormalizedView path("sound");
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({});
            EXPECT_EQ(correctResourcePath({ { sound } }, path, *vfs, mp3), "sound/sound");
        }

        TEST(MiscResourceHelpersCorrectIconPath, shouldPreferOfficialOblivionMenuIconHierarchy)
        {
            constexpr VFS::Path::NormalizedView source("weapons/ironlongsword.dds");
            constexpr VFS::Path::NormalizedView oblivion("textures/menus/icons/weapons/ironlongsword.dds");
            const auto vfs
                = TestingOpenMW::createTestVFS({ { oblivion, nullptr } });
            EXPECT_EQ(correctIconPath(source, *vfs), "icons/weapons/ironlongsword.dds");
            vfs->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *vfs), oblivion);
        }

        TEST(MiscResourceHelpersCorrectIconPath, shouldUseLargestAvailableOblivionMenuIcon)
        {
            constexpr VFS::Path::NormalizedView source("icons/weapons/darkmace.dds");
            constexpr VFS::Path::NormalizedView full("textures/menus/icons/weapons/darkmace.dds");
            constexpr VFS::Path::NormalizedView medium("textures/menus80/icons/weapons/darkmace.dds");
            constexpr VFS::Path::NormalizedView small("textures/menus50/icons/weapons/darkmace.dds");
            const auto installed = TestingOpenMW::createTestVFS({ { medium, nullptr }, { small, nullptr } });
            EXPECT_EQ(correctIconPath(source, *installed), source);
            installed->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *installed), medium);
            const auto reduced = TestingOpenMW::createTestVFS({ { small, nullptr } });
            reduced->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *reduced), small);
            const auto replacement = TestingOpenMW::createTestVFS({ { medium, nullptr }, { full, nullptr } });
            replacement->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *replacement), full);
        }

        TEST(MiscResourceHelpersCorrectIconPath, shouldTranslateOblivionTgaAndRetainMorrowindFallback)
        {
            constexpr VFS::Path::NormalizedView source("icons/clutter/repairhammer.tga");
            constexpr VFS::Path::NormalizedView oblivion("textures/menus/icons/clutter/repairhammer.dds");
            const auto oblivionVfs
                = TestingOpenMW::createTestVFS({ { oblivion, nullptr } });
            oblivionVfs->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *oblivionVfs), oblivion);

            const auto empty = TestingOpenMW::createTestVFS({});
            empty->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctIconPath(source, *empty), "icons/clutter/repairhammer.dds");
        }

        struct MiscResourceHelpersCorrectResourcePathShouldRemoveExtraPrefix : TestWithParam<VFS::Path::NormalizedView>
        {
        };

        TEST_P(MiscResourceHelpersCorrectResourcePathShouldRemoveExtraPrefix, shouldMatchExpected)
        {
            const std::unique_ptr<const VFS::Manager> vfs = TestingOpenMW::createTestVFS({});
            EXPECT_EQ(correctResourcePath({ { sound } }, GetParam(), *vfs, mp3), "sound/foo.mp3");
        }

        const std::vector<VFS::Path::NormalizedView> pathsWithPrefix = {
            VFS::Path::NormalizedView("data/sound/foo.mp3"),
            VFS::Path::NormalizedView("data/notsound/sound/foo.mp3"),
            VFS::Path::NormalizedView("data/soundnot/sound/foo.mp3"),
            VFS::Path::NormalizedView("data/notsoundnot/sound/foo.mp3"),
        };

        INSTANTIATE_TEST_SUITE_P(
            PathsWithPrefix, MiscResourceHelpersCorrectResourcePathShouldRemoveExtraPrefix, ValuesIn(pathsWithPrefix));

        TEST(MiscResourceHelpersChangeExtensionToDds, original_extension_with_same_size_as_dds)
        {
            std::string path = "texture/bar.tga";
            ASSERT_TRUE(changeExtensionToDds(path));
            EXPECT_EQ(path, "texture/bar.dds");
        }

        TEST(MiscResourceHelpersChangeExtensionToDds, original_extension_greater_than_dds)
        {
            std::string path = "texture/bar.jpeg";
            ASSERT_TRUE(changeExtensionToDds(path));
            EXPECT_EQ(path, "texture/bar.dds");
        }

        TEST(MiscResourceHelpersChangeExtensionToDds, original_extension_smaller_than_dds)
        {
            std::string path = "texture/bar.xx";
            ASSERT_TRUE(changeExtensionToDds(path));
            EXPECT_EQ(path, "texture/bar.dds");
        }

        TEST(MiscResourceHelpersChangeExtensionToDds, does_not_change_dds_extension)
        {
            std::string path = "texture/bar.dds";
            EXPECT_FALSE(changeExtensionToDds(path));
            EXPECT_EQ(path, "texture/bar.dds");
        }

        TEST(MiscResourceHelpersCorrectTexturePath, shouldRepairReleasedOblivionTextureAliases)
        {
            constexpr VFS::Path::NormalizedView original(
                "textures/architecture/imperialcity/icinterior/ictowerrosette01.tga");
            constexpr VFS::Path::NormalizedView replacement(
                "textures/architecture/imperialcity/icinterior/ictowerrosetter01.dds");
            const auto vfs = TestingOpenMW::createTestVFS({ { replacement, nullptr } });
            vfs->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *vfs), replacement);
        }

        TEST(MiscResourceHelpersCorrectTexturePath, shouldPreferReplacementArchiveForOriginalAlias)
        {
            constexpr VFS::Path::NormalizedView original("textures/dungeons/sewers/sewerfloor02.dds");
            constexpr VFS::Path::NormalizedView replacement("textures/dungeons/sewers/sewerfloor01.dds");
            const auto vfs
                = TestingOpenMW::createTestVFS({ { original, nullptr }, { replacement, nullptr } });
            vfs->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *vfs), original);
        }

        TEST(MiscResourceHelpersCorrectTexturePath, shouldResolveNativeFaceGenEarDefaultWithoutOverridingMods)
        {
            constexpr VFS::Path::NormalizedView original("textures/facegen/ears/human/earshuman.dds");
            constexpr VFS::Path::NormalizedView native("textures/characters/imperial/earshuman.dds");
            const auto nativeOnly = TestingOpenMW::createTestVFS({ { native, nullptr } });
            EXPECT_EQ(correctTexturePath(original, *nativeOnly), original);
            nativeOnly->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *nativeOnly), native);
            const auto replacement = TestingOpenMW::createTestVFS({ { original, nullptr }, { native, nullptr } });
            replacement->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *replacement), original);
            const auto absent = TestingOpenMW::createTestVFS({});
            absent->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *absent), original);
        }

        TEST(MiscResourceHelpersCorrectTexturePath, shouldRepairReleasedOblivionDoubleExtensionSeparator)
        {
            constexpr VFS::Path::NormalizedView original("textures/architecture/kvatch/kvatchwood01..dds");
            constexpr VFS::Path::NormalizedView replacement("textures/architecture/kvatch/kvatchwood01.dds");
            const auto vfs = TestingOpenMW::createTestVFS({ { replacement, nullptr } });
            vfs->setResourceFallbacks(Oblivion::resourceFallbacks());
            EXPECT_EQ(correctTexturePath(original, *vfs), replacement);
        }

        TEST(MiscResourceHelpersChangeExtensionToDds, does_not_change_when_no_extension)
        {
            std::string path = "texture/bar";
            EXPECT_FALSE(changeExtensionToDds(path));
            EXPECT_EQ(path, "texture/bar");
        }
    }
}
