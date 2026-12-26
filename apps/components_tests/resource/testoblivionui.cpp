#include <games/oblivion/ui/effecttext.hpp>
#include <games/oblivion/ui/menubackground.hpp>
#include <games/oblivion/ui/oblivionui.hpp>
#include <components/testing/util.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <gtest/gtest.h>

namespace
{
    TEST(OblivionUi, WorldTintFollowsPlayerPagesAndLockpicking)
    {
        using namespace MWGui;
        using Oblivion::Ui::menuTint;
        for (const auto mode : { GM_None, GM_Dialogue, GM_Persuasion, GM_Loading, GM_LoadingWallpaper })
            EXPECT_EQ(menuTint(mode, false), osg::Vec3f());
        const auto tint = menuTint(GM_None, true);
        for (const auto mode : { GM_Inventory, GM_Journal, GM_Rest, GM_MainMenu, GM_Alchemy, GM_Container })
            EXPECT_EQ(menuTint(mode, false), tint);
        // Within one 8-bit step of the original colour transform.
        EXPECT_NEAR(tint.x(), 56.f / 255.f, 1.f / 255.f);
        EXPECT_NEAR(tint.y(), 35.f / 255.f, 1.f / 255.f);
        EXPECT_NEAR(tint.z(), -13.f / 255.f, 1.f / 255.f);
    }

    TEST(OblivionUi, MagicTextUsesEditorFieldsWhenSentenceFragmentsAreAbsent)
    {
        Oblivion::Ui::EffectLabels labels;
        labels.mRanges = { "R0", "R1", "R2" };
        labels.mDuration = "D:";
        labels.mArea = "A:";
        ESM4::SpellEffect effect{ ESM::fourCC("FIDG"), 6, 12, 3, ESM4::SpellEffect::Target, 0, {} };
        EXPECT_EQ(labels.describe("Fire", effect, 0, true), "Fire 6 D: 3 A: 12 R2");
        effect.mRange = ESM4::SpellEffect::Self;
        EXPECT_EQ(labels.describe("Fire", effect, 0, true), "Fire 6 D: 3 R0");
        EXPECT_EQ(labels.describe("Fire", effect, 0, false), "Fire 6 D: 3");
    }

    TEST(OblivionUi, MagicTextHonorsEffectFlagsAndDoesNotInventUnknownRanges)
    {
        using namespace ESM4::EffectProfile;
        Oblivion::Ui::EffectLabels labels;
        labels.mRanges = { "R0", "R1", "R2" };
        labels.mOn = "on";
        ESM4::SpellEffect effect{ ESM::fourCC("CHML"), 8, 20, 1, ESM4::SpellEffect::Touch, 0, {} };
        EXPECT_EQ(labels.describe("Name", effect, NoMagnitude | NoArea | NoDuration, true), "Name on R1");
        effect.mRange = 3;
        EXPECT_EQ(labels.describe("Name", effect, NoArea | NoDuration, true), "Name 8");
    }

    TEST(OblivionUi, MagicTextUsesLocalizedUnitsAndPluralForms)
    {
        Oblivion::Ui::EffectLabels labels;
        labels.mRanges = { "R0", "R1", "R2" };
        labels.mPoints = { "pt", "pts" };
        labels.mSeconds = { "sec", "secs" };
        labels.mFeet = "ft";
        labels.mOn = " on ";
        labels.mFor = "for";
        labels.mIn = "in";
        ESM4::SpellEffect effect{ ESM::fourCC("FRSH"), 1, 3, 5, ESM4::SpellEffect::Touch, 0, {} };
        EXPECT_EQ(labels.describe("F", effect, 0, true), "F 1 pt for 5 secs in 3 ft on R1");
        effect.mDuration = 1;
        effect.mMagnitude = 3;
        effect.mArea = 0;
        EXPECT_EQ(labels.describe("F", effect, 0, true), "F 3 pts for 1 sec on R1");
        effect.mId = ESM::fourCC("LGHT");
        EXPECT_EQ(labels.describe("L", effect, 0, false), "L 3 ft for 1 sec");
    }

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
