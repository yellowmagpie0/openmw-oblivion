#include <games/oblivion/ui/oblivionui.hpp>
#include <components/testing/util.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <gtest/gtest.h>

namespace
{
    struct Overlay : TestingOpenMW::VFSTestData
    {
        using VFSTestData::VFSTestData;
        void listResources(VFS::FileMap& out) override
        {
            for (const auto& [key, file] : mFiles)
                out.insert_or_assign(key, file);
        }
    };

    TEST(OblivionUi, EveryAliasRequiresGameDataAndUnknownAssetsRemainMissing)
    {
        VFS::Manager vfs;
        auto archive = Resource::makeOblivionUiArchive(vfs);
        VFS::FileMap files;
        archive->listResources(files);
        ASSERT_EQ(files.size(), 127);
        for (const auto& [path, file] : files)
            EXPECT_THROW(file->open(), std::runtime_error) << path.value();
        EXPECT_FALSE(archive->contains(VFS::Path::NormalizedView("textures/missing-mod.dds")));
        EXPECT_FALSE(archive->contains(VFS::Path::NormalizedView("meshes/missing.nif")));
    }

    TEST(OblivionUi, GameAndModArtOverrideDefaultsAndNativeIconsUseActualBytes)
    {
        VFS::Manager vfs;
        TestingOpenMW::VFSTestFile override("mod texture");
        TestingOpenMW::VFSTestFile icon("native icon");
        vfs.addArchive(Resource::makeOblivionUiArchive(vfs));
        VFS::FileMap files;
        files.emplace(VFS::Path::Normalized("textures/target.dds"), &override);
        files.emplace(VFS::Path::Normalized("textures/menus/icons/weapons/handtohand.dds"), &icon);
        files.emplace(VFS::Path::Normalized("textures/menus/misc/cursor.dds"), &icon);
        vfs.addArchive(std::make_unique<Overlay>(std::move(files)));
        vfs.buildIndex();
        const auto read = [&vfs](VFS::Path::NormalizedView path) {
            auto stream = vfs.get(path);
            return std::string(std::istreambuf_iterator<char>(*stream), std::istreambuf_iterator<char>());
        };
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/target.dds")), "mod texture");
        EXPECT_EQ(read(VFS::Path::NormalizedView("icons/k/stealth_handtohand.dds")), "native icon");
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/tx_cursor.dds")), "native icon");
        EXPECT_TRUE(vfs.exists(VFS::Path::NormalizedView("textures/menu_bar_gray.dds")));
        EXPECT_THROW(read(VFS::Path::NormalizedView("textures/unknown.dds")), std::runtime_error);
    }
}
