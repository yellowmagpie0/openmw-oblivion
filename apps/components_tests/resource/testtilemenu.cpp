#include <games/oblivion/ui/bookmarkup.hpp>
#include <games/oblivion/ui/controllericon.hpp>
#include <games/oblivion/ui/controllertext.hpp>
#include <games/oblivion/ui/effectterms.hpp>
#include <games/oblivion/ui/faceoptions.hpp>
#include <games/oblivion/ui/hudbrackets.hpp>
#include <games/oblivion/ui/hudmeter.hpp>
#include <games/oblivion/ui/itemratings.hpp>
#include <games/oblivion/ui/magiccolumns.hpp>
#include <games/oblivion/ui/menumodel.hpp>
#include <games/oblivion/ui/messagelayout.hpp>
#include <games/oblivion/ui/sticknavigation.hpp>
#include <games/oblivion/ui/tilemenu.hpp>

#include <components/vfs/bsaarchive.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <numbers>

namespace
{
    using Oblivion::Ui::TileMenu;

    TEST(OblivionBooks, RepairMarkupWithoutChangingTextOrSwallowingTheFollowingTag)
    {
        using Oblivion::Ui::normalizeBookMarkup;
        EXPECT_EQ(normalizeBookMarkup("<<font face=5>"), "<font face=5>");
        EXPECT_EQ(normalizeBookMarkup("<DIV align=\"left>"), "<DIV align=\"left\">");
        EXPECT_EQ(normalizeBookMarkup("<font color=“753B21”\r\n<div align='center'>"),
            "<font color=\"753B21\"\r\n><div align='center'>");
        const std::string original = "<div align=\"center\">“a” 'b'\r\n<BR><img src=\"a b.dds\"></div>";
        EXPECT_EQ(normalizeBookMarkup(original), original);
        EXPECT_EQ(normalizeBookMarkup("<div align=center>Title</div>\r\n<P>"), "<div align=center>Title<P>");
        EXPECT_EQ(normalizeBookMarkup("</DIV>\n<p>"), "<p>");
        EXPECT_EQ(normalizeBookMarkup("</DIV><p>"), "<p>");
        EXPECT_EQ(normalizeBookMarkup("</div>\n<br>"), "</div>\n<br>");
    }

    TEST(OblivionBooks, DistinguishSourceLineEndingsFromPrintedParagraphs)
    {
        using Oblivion::Ui::normalizeBookMarkup;
        EXPECT_EQ(normalizeBookMarkup("word.\r\n<p>"), "word.<p>");
        EXPECT_EQ(normalizeBookMarkup("word.\n\n<p>"), "word.\n\n<p>");
        EXPECT_EQ(normalizeBookMarkup("word.\r\n</div>\r\n<p>"), "word.<p>");
        EXPECT_EQ(normalizeBookMarkup("word.\r\n<DIV align=left>\r\n<p>"), "word.\r\n<DIV align=left><p>");
        EXPECT_EQ(normalizeBookMarkup("</font></div>\r\n<p>"), "</font></div>\r\n<p>");
        EXPECT_EQ(normalizeBookMarkup("]\r\n<BR>", true), "]<BR>");
        EXPECT_EQ(normalizeBookMarkup("<BR>  \r\n   text"), "<BR>\r\n   text");
        EXPECT_EQ(normalizeBookMarkup("<BR>  text"), "<BR>  text");
    }

    TEST(OblivionItemRatings, WeightUsesATenthWithoutTrailingZeroes)
    {
        EXPECT_EQ(Oblivion::Ui::itemWeight(.25f), "0.3");
        EXPECT_EQ(Oblivion::Ui::itemWeight(.1f), "0.1");
        EXPECT_EQ(Oblivion::Ui::itemWeight(22.f), "22");
        EXPECT_EQ(Oblivion::Ui::itemWeight(0.f), "0");
    }

    TEST(OblivionItemRatings, SkillConditionAndWeaponTypeDetermineTheDisplayedColumns)
    {
        // Imperial in the starting cell. Compare the separate entries in
        // the inventory with the same items after raising the relevant skills.
        using namespace ESM4::WeaponType;
        Oblivion::Ui::ItemRatings ratings{
            { -20, .4f, 1.f, .5f, .5f, .2f, 1.5f, .5f, .5f, .75f, .5f },
            { .35f, 1.f, 0.f, 1.f }, 40, 30, 50, 10, 10, 5, 15, 5 };
        EXPECT_EQ(ratings.damage(BladeOneHand, 24, 1), 4);
        EXPECT_EQ(ratings.damage(BluntTwoHand, 28, 1), 5);
        EXPECT_EQ(ratings.damage(Bow, 20, 1), 2);
        EXPECT_EQ(ratings.damage(Bow, 15, 1), 2);
        EXPECT_EQ(ratings.damage(BladeOneHand, 5, 1), 1);
        EXPECT_FALSE(ratings.damage(Staff, 0, 1));
        EXPECT_EQ(ratings.armor(true, 1875, 1), 8);
        EXPECT_EQ(ratings.armor(true, 750, 1), 3);
        EXPECT_EQ(ratings.armor(false, 500, 1), 1);

        ratings.mStrength = ratings.mAgility = ratings.mBlade = ratings.mMarksman = ratings.mHeavy = 100;
        EXPECT_EQ(ratings.damage(BladeOneHand, 24, 1), 26);
        EXPECT_EQ(ratings.damage(BladeOneHand, 24, .5f), 19);
        EXPECT_EQ(ratings.damage(BluntTwoHand, 28, 1), 6);
        EXPECT_EQ(ratings.damage(Bow, 20, 1), 21);
        EXPECT_EQ(ratings.damage(Bow, 15, 1), 16);
        EXPECT_EQ(ratings.armor(true, 1875, 1), 18);
        EXPECT_EQ(ratings.armor(true, 1875, .75f), 14);
        EXPECT_EQ(ratings.armor(false, 500, 1), 1);

        ratings.mStrength = ratings.mLuck = 10;
        ratings.mBlade = 1;
        EXPECT_EQ(ratings.damage(BladeOneHand, 5, 1), 0);
    }

    // Keep the default suite independent of proprietary content. Opt in by
    // pointing OBLIVION_UI_DATA at a local installation's Data directory.
    std::vector<std::filesystem::path> installedArchives()
    {
        if (const char* data = std::getenv("OBLIVION_UI_DATA"); data && *data)
            return { std::filesystem::path(data) / "Oblivion - Misc.bsa" };
        return {};
    }

    class InstalledOblivionMenus : public testing::TestWithParam<std::filesystem::path>
    {
    };

    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(InstalledOblivionMenus);
    INSTANTIATE_TEST_SUITE_P(Stock, InstalledOblivionMenus, testing::ValuesIn(installedArchives()));

    TEST_P(InstalledOblivionMenus, CharacterEditorExposesAllInstalledFaceControlsExactlyOnce)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(
            GetParam().parent_path() / "Oblivion - Meshes.bsa", nullptr));
        manager.buildIndex();
        const auto controls = ESM4::loadFaceGenControls(*manager.get(VFS::Path::NormalizedView("facegen/si.ctl")));
        const auto names = [&](bool tone) {
            std::vector<std::string_view> labels;
            std::vector<const ESM4::FaceGenControl*> axes;
            for (const auto& section : Oblivion::Ui::faceSections(controls, tone))
            {
                labels.push_back(section.mName);
                EXPECT_FALSE(section.mAxes.empty());
                for (const auto axis : section.mAxes)
                {
                    EXPECT_TRUE(tone ? axis.mGroup == 2 : axis.mGroup == 0 || axis.mGroup == 1);
                    axes.push_back(axis.mControl);
                }
            }
            for (int i = tone ? 2 : 0; i < (tone ? 3 : 2); ++i)
                for (const auto& control : controls.mGroups[i])
                    EXPECT_EQ(std::ranges::count(axes, &control), 1) << control.mName;
            return labels;
        };
        EXPECT_EQ(names(false), (std::vector<std::string_view>{
            "Face", "Brow", "Cheeks", "Chin", "Eyes", "Forehead", "Jaw", "Mouth", "Nose" }));
        EXPECT_EQ(names(true), (std::vector<std::string_view>{ "Skin", "Beard", "Eyes", "Eyebrows", "Lips", "Nose" }));
    }

    TEST_P(InstalledOblivionMenus, EvaluateEveryMenuAndIncludedPrefab)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        int documents = 0;
        for (const auto& entry : manager.getRecursiveDirectoryIterator(std::string_view("menus/")))
        {
            const auto path = entry.value();
            if (!path.ends_with(".xml") || path.starts_with("menus/prefabs/"))
                continue;
            // These four legacy files contain only a comment.
            if (path == "menus/scroll_menu.xml" || path == "menus/birthsign_menu.xml"
                || path == "menus/chargen/attributes_menu.xml" || path == "menus/chargen/specilization_menu.xml")
                continue;
            SCOPED_TRACE(path);
            TileMenu menu(manager, path);
            for (float width : { 1280.f, 1536.f, 960.f * 16 / 9 })
            {
                SCOPED_TRACE(width);
                const auto inspect = [&](const auto& self, const TileMenu::Tile& tile) -> void {
                    for (const auto* key : { "x", "y", "width", "height", "visible", "alpha" })
                        EXPECT_TRUE(std::isfinite(menu.number(tile, key))) << TileMenu::name(tile) << " " << key;
                    menu.value(tile, "string");
                    menu.value(tile, "filename");
                    for (const auto* child : menu.children(tile))
                        self(self, *child);
                };
                for (bool controller : { false, true })
                {
                    SCOPED_TRACE(controller);
                    menu.setController(controller);
                    menu.layout(width, 960, [](const auto&) { return std::pair{ 90.f, 28.f }; });
                    inspect(inspect, menu.root());
                }
            }
            ++documents;
        }
        EXPECT_GE(documents, 63);
    }

    TEST_P(InstalledOblivionMenus, HiddenHudOverlaysFollowScreenInsetsAndRemainingBreath)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu guide(manager, "menus/main/safe_zone.xml");
        TileMenu breath(manager, "menus/breath_meter_menu.xml");
        guide.layout(1280, 960);
        breath.layout(1280, 960);
        EXPECT_FALSE(guide.visible(guide.root()));
        EXPECT_FALSE(breath.visible(breath.root()));
        guide.set("hudsafezone", "visible", 2);
        breath.set("breathmenu", "visible", 2);
        const auto* right = guide.find("safe_right_2");
        const auto* bottom = guide.find("safe_bottom");
        const auto* fill = breath.find("breath_progress_ribbon");
        ASSERT_NE(right, nullptr);
        ASSERT_NE(bottom, nullptr);
        ASSERT_NE(fill, nullptr);
        EXPECT_FLOAT_EQ(guide.number(*right, "x"), 1280 - 40);
        EXPECT_FLOAT_EQ(guide.number(*bottom, "y"), 960 - 20);
        guide.set("screen()", "cropx", 12);
        guide.set("screen()", "cropy", 8);
        for (float width : { 1280.f, 1536.f, 960.f * 16 / 9 })
        {
            guide.layout(width, 960);
            EXPECT_TRUE(guide.visible(guide.root()));
            EXPECT_NEAR(guide.number(*right, "x"), width - 24, .01f);
            EXPECT_FLOAT_EQ(guide.number(*bottom, "y"), 952);
            for (float remaining : { 100.f, 50.f, 0.f })
            {
                breath.set("breath_progress_ribbon", "user1", remaining);
                breath.layout(width, 960);
                EXPECT_TRUE(breath.visible(breath.root()));
                EXPECT_FLOAT_EQ(breath.number(*fill, "width"), 284 * remaining / 100);
            }
        }
    }

    TEST_P(InstalledOblivionMenus, PersuasionWedgesTurnFromThePreviousChoiceToTheInstalledSelector)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(
            GetParam().parent_path() / "Oblivion - Meshes.bsa", nullptr));
        manager.buildIndex();
        using Oblivion::Ui::MenuModel;
        TileMenu menu(manager, "menus/dialog/persuasion_menu.xml");
        const MenuModel dimmer(manager, menu, "dimmer_1");
        const MenuModel cursor(manager, menu, "gradient_image");
        EXPECT_TRUE(cursor.texture("Selector").ends_with("/selector.dds"));
        EXPECT_TRUE(cursor.texture("Frame").ends_with("/frame.dds"));
        EXPECT_TRUE(dimmer.texture("dimer").ends_with("/dimer.dds"));
        for (const int size : { 25, 50, 75, 100 })
        {
            const MenuModel gradient(manager, menu, "gradient_" + std::to_string(size));
            EXPECT_TRUE(gradient.texture("Gr").ends_with("/admire_" + std::to_string(size) + ".dds"));
            for (unsigned i = 1; i <= 4; ++i)
            {
                SCOPED_TRACE(std::to_string(size) + " sector " + std::to_string(i));
                const auto duration = gradient.duration(i);
                const auto start = gradient.sample(i, "Gr", 0).mRotateY;
                const auto half = gradient.sample(i, "Gr", duration / 2).mRotateY;
                const auto stop = gradient.sample(i, "Gr", duration).mRotateY;
                EXPECT_GT(duration, .5f);
                EXPECT_LT(start, half);
                EXPECT_LT(half, stop);
                // Allow the small offsets in the exported selector poses.
                EXPECT_NEAR(stop - start, std::numbers::pi_v<float> / 2, .02f);
                for (const auto target : { cursor.sample(i, "Selector", 0), dimmer.sample(i, "dimer", 0) })
                    EXPECT_NEAR(std::remainder(stop - target.mRotateY, 2 * std::numbers::pi_v<float>), 0, .02f);
            }
        }
    }

    TEST_P(InstalledOblivionMenus, HotkeyWheelBindsAllEightNamedSelectorPosesInSlotOrder)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(
            GetParam().parent_path() / "Oblivion - Meshes.bsa", nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/main/quickkeys_menu.xml");
        const Oblivion::Ui::MenuModel paper(manager, menu, "background_selector_image2");
        const Oblivion::Ui::MenuModel wheel(manager, menu, "selector_image");
        EXPECT_TRUE(paper.texture("Wheel").ends_with("/pc_background_paper_numbers.dds"));
        EXPECT_TRUE(wheel.texture("Wheel").ends_with("/metal_wheel.dds"));
        EXPECT_TRUE(wheel.texture("Selector").ends_with("/selector.dds"));
        // The installed poses vary slightly from 45-degree increments.
        for (int slot = 1; slot <= 8; ++slot)
        {
            const auto pose = wheel.sample(slot, "Selector", 0);
            const float angle = (slot - 2) * std::numbers::pi_v<float> / 4;
            EXPECT_NEAR(std::remainder(pose.mRotateZ + angle, 2 * std::numbers::pi_v<float>), 0, .02f);
        }
    }

    TEST_P(InstalledOblivionMenus, LockModelsBindBothPickMeshesAndPlayTheInstalledOpeningAndBreakSequences)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(
            GetParam().parent_path() / "Oblivion - Meshes.bsa", nullptr));
        manager.buildIndex();
        using Oblivion::Ui::MenuModel;
        TileMenu menu(manager, "menus/lockpick_menu.xml");
        const MenuModel bolt(manager, menu, "lockpick_bolt");
        EXPECT_TRUE(bolt.texture("Loop").ends_with("/loop.dds"));
        EXPECT_TRUE(bolt.texture("Bolt").ends_with("/bolt.dds"));
        const float open = bolt.duration(1);
        EXPECT_GT(open, 1);
        EXPECT_FLOAT_EQ(bolt.sample(1, "Bolt", -1).mX, 0);
        EXPECT_GT(bolt.sample(1, "Bolt", .1f).mX, 0);
        EXPECT_LT(bolt.sample(1, "Bolt", open).mX, -100);
        EXPECT_FLOAT_EQ(bolt.sample(1, "Bolt", open).mX, bolt.sample(1, "Bolt", 60).mX);
        for (const auto& name : { "gear_left", "gear_right" })
        {
            EXPECT_FALSE(bolt.texture(name).empty());
            EXPECT_GT(bolt.sample(1, name, .15f).mRotateZ, 0);
            EXPECT_LT(bolt.sample(1, name, open).mRotateZ, -5);
        }

        const MenuModel tumbler(manager, menu, "lockpick_tumbler_1");
        EXPECT_TRUE(tumbler.texture("Tumbler_01").ends_with("/tumbler.dds"));
        EXPECT_TRUE(tumbler.texture("spring01").ends_with("/spring.dds"));
        const float up = tumbler.sample(1, "Tumbler_01", tumbler.duration(1)).mY;
        const float down = tumbler.sample(2, "Tumbler_01", tumbler.duration(2)).mY;
        EXPECT_GT(up, 50);
        EXPECT_NEAR(up, -down, 1.f);
        const MenuModel key(manager, menu, "lockpick_pick", "lockpicking/skeletonkeypick.nif");
        EXPECT_TRUE(key.texture("pickB").ends_with("/skeletonkeypickb.dds"));
        const MenuModel pick(manager, menu, "lockpick_pick");
        EXPECT_TRUE(pick.texture("pickB").ends_with("/pickb.dds"));
        EXPECT_TRUE(pick.texture("pickC").ends_with("/pickc.dds"));
        const auto tip = pick.sample(2, "pickC", pick.duration(2) / 2);
        const auto handle = pick.sample(2, "pickB", pick.duration(2) / 2);
        EXPECT_GT(tip.mX, 0);
        EXPECT_LT(handle.mX, 0);
        EXPECT_LT(tip.mY, 0);
        EXPECT_LT(handle.mY, 0);
        EXPECT_LT(tip.mRotateZ * handle.mRotateZ, 0);
    }

    TEST_P(InstalledOblivionMenus, PageBracketsFollowAllTwelveInstalledAnimationSequences)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(
            GetParam().parent_path() / "Oblivion - Meshes.bsa", nullptr));
        manager.buildIndex();
        TileMenu hud(manager, "menus/main/hud_main_menu.xml");
        const Oblivion::Ui::HudBrackets brackets(manager, hud);
        for (const auto& image : brackets.images())
        {
            EXPECT_TRUE(image.mTexture.starts_with("textures/menus/hud/"));
            EXPECT_LT(image.mCrop.mWidth, 1);
            EXPECT_LT(image.mCrop.mHeight, 1);
        }
        for (int from = 1; from <= 4; ++from)
        {
            for (int to = 1; to <= 4; ++to)
            {
                if (from == to)
                    continue;
                SCOPED_TRACE(std::to_string(from) + " to " + std::to_string(to));
                const auto start = brackets.sample(from, to, 0);
                const auto moving = brackets.sample(from, to, .18f);
                const auto end = brackets.sample(from, to, 1);
                const auto held = brackets.sample(from, to, 60);
                EXPECT_EQ(brackets.sound(from, to), "UIMenuBracket");
                for (std::size_t i = 0; i < end.size(); ++i)
                {
                    EXPECT_GT(end[i].mWidth, 0);
                    EXPECT_GT(end[i].mHeight, 0);
                    EXPECT_FLOAT_EQ(end[i].mLeft, held[i].mLeft);
                    EXPECT_GT(std::abs(moving[i].mLeft - start[i].mLeft), 1);
                    if (from < to)
                        EXPECT_LT(start[i].mLeft, end[i].mLeft);
                    else
                        EXPECT_GT(start[i].mLeft, end[i].mLeft);
                }
            }
        }
    }

    TEST(OblivionTiles, MeterFollowsTheEffectThatWillExpireLast)
    {
        using namespace Oblivion::Ui;
        EffectTimer timer;
        timer.include(0, 30);
        EXPECT_FALSE(timer.mRemaining);
        timer.include(20, 40);
        timer.include(7, 90);
        ASSERT_EQ(timer.mRemaining, 20);
        EXPECT_EQ(timer.mDuration, 40);
        EXPECT_EQ(meterFrame(*timer.mRemaining / timer.mDuration, 31), 15);
        timer.include(25, 25);
        EXPECT_EQ(meterFrame(*timer.mRemaining / timer.mDuration, 31), 0);
        EXPECT_EQ(meterFrame(1.1f, 31), 0);
        EXPECT_EQ(meterFrame(-0.2f, 31), 30);
        EXPECT_EQ(meterFrame(0, 1), 0);
    }

    TEST_P(InstalledOblivionMenus, TimedHudEffectsUseSeparateClocksAndWrapAfterTheFirstRow)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu hud(manager, "menus/main/hud_main_menu.xml");
        TileMenu reticle(manager, "menus/main/hud_reticle.xml");
        const auto* enemy = reticle.find("hudreticle_enemy_health");
        ASSERT_NE(enemy, nullptr);
        const auto* first = hud.instantiate("icon_template", "magic_icons", "first");
        const auto* next = hud.instantiate("icon_template", "magic_icons", "next");
        ASSERT_NE(first, nullptr);
        ASSERT_NE(next, nullptr);
        const auto* timer = hud.find("first/icon_timer");
        const auto* other = hud.find("next/icon_timer");
        ASSERT_NE(timer, nullptr);
        ASSERT_NE(other, nullptr);
        hud.set("first", "alpha", 255);
        hud.set("first", "user1", 15);
        hud.set("first/icon_timer", "user2", 0.5f);
        hud.set("next", "alpha", 255);
        hud.set("next", "user0", 15);
        hud.set("next", "user1", 7);
        hud.set("next/icon_timer", "user2", 0.25f);
        hud.layout(1280, 960);
        EXPECT_EQ(hud.value(*timer, "filename"), reticle.value(*enemy, "filename"));
        EXPECT_FALSE(hud.value(*timer, "filename").empty());
        EXPECT_TRUE(hud.visible(*timer));
        EXPECT_TRUE(hud.visible(*other));
        EXPECT_FLOAT_EQ(hud.number(*timer, "user2"), 0.5f);
        EXPECT_FLOAT_EQ(hud.number(*other, "user2"), 0.25f);
        EXPECT_FLOAT_EQ(hud.number(*first, "x"), hud.number(*next, "x"));
        EXPECT_GT(hud.number(*next, "y"), hud.number(*first, "y"));
        hud.set("first", "alpha", 128);
        hud.layout(1280, 960);
        EXPECT_FALSE(hud.visible(*timer));
        EXPECT_TRUE(hud.visible(*other));
    }

    TEST_P(InstalledOblivionMenus, SubtitleReservesTheHudAndReturnsToTheStockMarginWhenItClears)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/main/hud_subtitle_menu.xml");
        menu.set("hudsubtitlemenu", "visible", 2);
        menu.set("hudsubtitle_text", "visible", 2);
        menu.set("screen()", "cropy", 12);
        const auto* caption = menu.find("hudsubtitle_text");
        ASSERT_NE(caption, nullptr);
        for (float width : { 1280.f, 1536.f, 960.f * 16 / 9 })
        {
            for (float height : { 32.f, 96.f })
            {
                for (float bottom : { 960.f, 675.f, 750.f, 960.f })
                {
                    menu.set("hudsubtitle_text", "user1", bottom);
                    menu.layout(width, 960, [=](const auto&) { return std::pair{ 620.f, height }; });
                    EXPECT_FLOAT_EQ(menu.number(*caption, "height"), height);
                    EXPECT_FLOAT_EQ(menu.number(*caption, "y") + height, std::min(960 - 24 - 115.f, bottom));
                    EXPECT_NEAR(menu.number(*caption, "x"), width / 2, .01f);
                }
            }
        }
    }

    TEST(OblivionTiles, ControllerBindingsUseTheOriginalButtonOrder)
    {
        using Oblivion::Ui::controllerIcon;
        EXPECT_EQ(controllerIcon(SDLUtil::sdlControllerButtonToString(SDL_CONTROLLER_BUTTON_A)), 4);
        EXPECT_EQ(controllerIcon(SDLUtil::sdlControllerButtonToString(SDL_CONTROLLER_BUTTON_X)), 6);
        EXPECT_EQ(controllerIcon(SDLUtil::sdlControllerButtonToString(SDL_CONTROLLER_BUTTON_LEFTSHOULDER)), 9);
        EXPECT_EQ(controllerIcon(SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERLEFT)), 10);
        EXPECT_EQ(controllerIcon(SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERRIGHT)), 11);
        EXPECT_EQ(controllerIcon({}), -1);
    }

    TEST(OblivionTiles, ControllerNameEditingReplacesTheDefaultAndAdvancesByCharacter)
    {
        Oblivion::Ui::ControllerText edit{ U"Default", 0, 7 };
        const auto press = [&](int button) { EXPECT_TRUE(edit.press(button, 64)); };
        press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        EXPECT_EQ(edit.mText, U"Z");
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        press(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        EXPECT_EQ(edit.mText, U"Ab");
        press(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        press(SDL_CONTROLLER_BUTTON_Y);
        EXPECT_EQ(edit.mText, U"Ab a");
        press(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        press(SDL_CONTROLLER_BUTTON_X);
        EXPECT_EQ(edit.mText, U"Aba");
        EXPECT_EQ(edit.mStart, 2);
        EXPECT_EQ(edit.mLength, 0);
        press(SDL_CONTROLLER_BUTTON_X);
        EXPECT_EQ(edit.mText, U"Aa");
        press(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        press(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        EXPECT_EQ(edit.mText, U"Aa9");
        press(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        EXPECT_EQ(edit.mText, U"Aa-");
        EXPECT_FALSE(edit.press(SDL_CONTROLLER_BUTTON_B, 64));
    }

    TEST(OblivionTiles, ControllerNameEditingRespectsTypedTextAndTheFieldLimit)
    {
        Oblivion::Ui::ControllerText edit{ U"É水", 2, 0 };
        const auto press = [&](int button) { EXPECT_TRUE(edit.press(button, 2)); };
        press(SDL_CONTROLLER_BUTTON_DPAD_UP);
        press(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        EXPECT_EQ(edit.mText, U"É水");
        press(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        press(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        EXPECT_EQ(edit.mText, U"É水");
        press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        EXPECT_EQ(edit.mText, U"Éz");
        press(SDL_CONTROLLER_BUTTON_X);
        press(SDL_CONTROLLER_BUTTON_X);
        press(SDL_CONTROLLER_BUTTON_X);
        EXPECT_TRUE(edit.mText.empty());
        EXPECT_EQ(edit.mStart, 0);
        EXPECT_EQ(edit.mLength, 0);
    }

    TEST(OblivionTiles, LeftStickNavigatesOnceThenRepeatsUntilReleased)
    {
        Oblivion::Ui::StickNavigation stick;
        EXPECT_EQ(stick.move(.22f, .14f, 1), SDL_CONTROLLER_BUTTON_INVALID);
        EXPECT_EQ(stick.move(.86f, .11f, .016f), SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        EXPECT_EQ(stick.move(.48f, .15f, .01f), SDL_CONTROLLER_BUTTON_INVALID);
        EXPECT_EQ(stick.move(.90f, .15f, .27f), SDL_CONTROLLER_BUTTON_INVALID);
        EXPECT_EQ(stick.move(.90f, .15f, .14f), SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        EXPECT_EQ(stick.move(.80f, .15f, .14f), SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        EXPECT_EQ(stick.move(.10f, -.94f, .01f), SDL_CONTROLLER_BUTTON_DPAD_UP);
        EXPECT_EQ(stick.move(0, 0, .1f), SDL_CONTROLLER_BUTTON_INVALID);
        EXPECT_EQ(stick.move(0, -.78f, .01f), SDL_CONTROLLER_BUTTON_DPAD_UP);
        EXPECT_EQ(stick.move(-.93f, 0, .01f), SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        EXPECT_EQ(stick.move(0, .8f, .01f), SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    }

    TEST(OblivionTiles, WheelSelectsClockwiseFromTopAndIgnoresDrift)
    {
        using Oblivion::Ui::StickNavigation;
        EXPECT_EQ(StickNavigation::slot(.12f, -.25f), -1);
        int slot = 0;
        for (const auto& [x, y] : { std::pair{ 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 },
                 { -1, 1 }, { -1, 0 }, { -1, -1 } })
        {
            EXPECT_EQ(StickNavigation::slot(x * .68f, y * .68f), slot);
            ++slot;
        }
    }

    TEST_P(InstalledOblivionMenus, MessageSpacingFollowsTheInstalledButtonGapAcrossReflows)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/message_menu.xml");
        const auto* paper = menu.find("background");
        const auto* body = menu.find("message_text");
        const auto* first = menu.find("button_1");
        const auto* second = menu.find("button_2");
        ASSERT_NE(paper, nullptr);
        ASSERT_NE(body, nullptr);
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        menu.set("message_text", "string", menu.string("_continue"));
        menu.set("button_1", "string", menu.string("_yes"));
        menu.set("button_2", "string", menu.string("_no"));
        for (const int replies : { 1, 2, 3, 10, 2, 1 })
        {
            for (int n = 2; n <= 10; ++n)
                menu.set("button_" + std::to_string(n), "visible", n <= replies ? 2 : 1);
            for (const float lines : { 1.f, 3.f, 1.f })
            {
                SCOPED_TRACE(replies);
                SCOPED_TRACE(lines);
                const auto metrics = [&](const auto& tile) {
                    return std::pair{ 120.f, 25.f * (&tile == body ? lines : 1.f) };
                };
                Oblivion::Ui::layoutMessage(menu, 1280, 960, metrics);
                const auto gap = menu.number(*second, "y") - menu.number(*first, "y") - menu.number(*first, "height");
                ASSERT_GT(gap, 0);
                EXPECT_FLOAT_EQ(menu.number(*body, "height"), 25 * lines + gap);
                EXPECT_FLOAT_EQ(menu.number(*first, "height"), 25 + gap);
                const auto height = menu.number(*paper, "height");
                Oblivion::Ui::layoutMessage(menu, 1706, 960, metrics);
                EXPECT_FLOAT_EQ(menu.number(*paper, "height"), height);
                const auto* last = menu.find("button_" + std::to_string(replies));
                ASSERT_NE(last, nullptr);
                EXPECT_FLOAT_EQ(menu.number(*last, "height"), 25 + gap);
                EXPECT_GE(height, menu.number(*last, "y") + menu.number(*last, "height"));
            }
        }
    }

    TEST_P(InstalledOblivionMenus, ActionPromptUsesTheSameControllerAtlasAsTheBindingsPage)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu hud(manager, "menus/main/hud_info_menu.xml");
        TileMenu controls(manager, "menus/options/xcontrols_menu.xml");
        ASSERT_NE(controls.instantiate("xcontrols_template", "xcontrols_list_pane", "binding"), nullptr);
        const auto* binding = controls.find("binding/xcontrols_template_button_icon");
        const auto* button = hud.find("hudinfo_action_icon");
        const auto* text = hud.find("hudinfo_action_text");
        ASSERT_NE(binding, nullptr);
        ASSERT_NE(button, nullptr);
        ASSERT_NE(text, nullptr);
        hud.set("hudinfomenu", "visible", 2);
        const auto label = hud.string("_activate");
        ASSERT_FALSE(label.empty());
        hud.set("hudinfomenu", "user0", label);
        controls.layout(1280, 960);
        for (float width : { 1280.f, 1536.f, 960.f * 16 / 9 })
        {
            hud.set("hudinfomenu", "user2", 1);
            hud.layout(width, 960);
            EXPECT_FALSE(hud.visible(*text));
            EXPECT_FALSE(hud.visible(*button));
            hud.set("hudinfomenu", "user2", 2);
            for (int index = 0; index < 12; ++index)
            {
                const auto key = "_crop_" + std::to_string(index);
                const float crop = hud.number(*button, key, -1);
                ASSERT_GE(crop, 0);
                EXPECT_FLOAT_EQ(controls.number(*binding, key, -1), crop);
                hud.set("hudinfo_action_icon", "cropx", crop);
                hud.layout(width, 960);
                EXPECT_TRUE(hud.visible(*text));
                EXPECT_TRUE(hud.visible(*button));
                EXPECT_EQ(hud.value(*text, "string"), label);
                EXPECT_FLOAT_EQ(hud.number(*button, "cropx"), crop);
                EXPECT_EQ(hud.value(*button, "filename"), controls.value(*binding, "filename"));
            }
        }
    }

    TEST_P(InstalledOblivionMenus, PlayerPageHintsFollowTheInputDeviceAndKeepTheirOwnButton)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        for (const auto& [page, hints] : { std::pair{ "inventory", "inv_xbox_hints" },
                 std::pair{ "magic", "magic_xbox_hints" }, std::pair{ "stats", "stats_xbox_hints" },
                 std::pair{ "map", "map_xbox_hints" } })
        {
            SCOPED_TRACE(page);
            TileMenu menu(manager, std::string("menus/main/") + page + "_menu.xml");
            const auto* group = menu.find(hints);
            ASSERT_NE(group, nullptr);
            if (menu.find("inventorymenu"))
                menu.set("inventorymenu", "user11", menu.string("_equip"));
            for (float width : { 1280.f, 1536.f, 960.f * 16 / 9 })
            {
                menu.layout(width, 960);
                EXPECT_FALSE(menu.visible(*group));
                EXPECT_TRUE(menu.setController(true));
                menu.layout(width, 960);
                EXPECT_TRUE(menu.visible(*group));
                EXPECT_FALSE(menu.setController(true));
                for (const auto* hint : TileMenu::children(*group))
                {
                    const auto name = std::string(TileMenu::name(*hint));
                    SCOPED_TRACE(name);
                    const auto* icon = menu.find(name + "/xbox_floating_hint_icon");
                    const auto* text = menu.find(name + "/xbox_floating_hint_text");
                    ASSERT_NE(icon, nullptr);
                    ASSERT_NE(text, nullptr);
                    if (menu.visible(*hint))
                    {
                        EXPECT_FALSE(menu.value(*text, "string").empty());
                    }
                    const int crop = name.ends_with("left_stick") ? 512 : name.ends_with("right_stick") ? 576
                        : name.ends_with("quickkey") ? 64 : name.ends_with("drop") || name.ends_with("_x") ? 0 : 128;
                    EXPECT_EQ(menu.number(*icon, "cropx", -1), crop);
                }
                EXPECT_TRUE(menu.setController(false));
                menu.layout(width, 960);
                EXPECT_FALSE(menu.visible(*group));
            }
        }
    }

    TEST_P(InstalledOblivionMenus, ServiceAndNotificationActionsResolveScopedButtonArt)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        struct Action
        {
            const char* mPath;
            const char* mButton;
            int mOffset;
        };
        constexpr Action actions[]{
            { "generic/quest_added", "qadd_button", 128 },
            { "generic/quest_added", "qadd_button_2", 0 },
            { "generic/skill_perk", "skillperk_ok_button", 128 },
            { "book_menu", "book_prev", 320 },
            { "book_menu", "book_next", 256 },
            { "book_menu", "book_take", 0 },
            { "book_menu", "book_scroll_exit", 192 },
            { "dialog/persuasion_menu", "persuasion_bribe_button", 64 },
            { "dialog/persuasion_menu", "persuasion_start_button", 128 },
            { "dialog/persuasion_menu", "persuasion_rotate_button", 0 },
            { "dialog/persuasion_menu", "persuasion_exit_button", 192 },
            { "lockpick_menu", "lockpick_auto_attempt", 0 },
            { "dialog/alchemy", "alchemy_button_create", 0 },
            { "training_menu", "train_button_train", 128 },
            { "training_menu", "train_button_exit", 192 },
            { "container_menu", "cont_button_haggle", 64 },
            { "container_menu", "cont_button_take_all", 0 },
            { "repair_menu", "rep_button_repair_all", 64 },
            { "sleep_wait_menu", "sleep_button_sleep_wait", 128 },
            { "sleep_wait_menu", "sleep_button_cancel", 192 },
            { "quantity_menu", "quantity_button_okay", 128 },
            { "quantity_menu", "quantity_button_cancel", 192 },
            { "options/save_menu", "save_button_return", 192 },
            { "options/load_menu", "load_return_button", 192 },
        };
        for (const auto& [path, name, offset] : actions)
        {
            SCOPED_TRACE(name);
            TileMenu menu(manager, std::string("menus/") + path + ".xml");
            const auto* button = menu.find(name);
            ASSERT_NE(button, nullptr);
            const TileMenu::Tile* icon = nullptr;
            for (const auto* child : menu.children(*button))
            {
                const auto tile = TileMenu::name(*child);
                if (tile.ends_with("_on") || tile == "button_no_background_icon")
                    icon = child;
            }
            ASSERT_NE(icon, nullptr);
            for (const bool pad : { false, true, false })
            {
                menu.setController(pad);
                menu.layout(1280, 960);
                EXPECT_EQ(menu.value(*icon, "filename").ends_with("all_xbox_buttons.dds"), pad);
                if (pad)
                {
                    EXPECT_EQ(menu.number(*icon, "cropx", -1), offset);
                }
                else
                {
                    EXPECT_EQ(menu.number(*button, "user20"), 1);
                }
            }
        }
    }

    TEST_P(InstalledOblivionMenus, DialogueKeepsItsFloatingArrowsForShortTopicLists)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/dialog/dialog_menu.xml");
        const auto* bar = menu.find("dialog_scroll_bar");
        ASSERT_NE(bar, nullptr);
        menu.set("dialog_scroll_bar", "user2", 0);
        menu.set("dialog_scroll_bar", "visible", 2);
        menu.layout(1280, 960);
        EXPECT_EQ(menu.number(*bar, "user10"), 1);
        EXPECT_GT(menu.number(*bar, "height"), 0);
        for (const auto* arrow : { "vertical_scroll_top", "vertical_scroll_bottom", "vertical_scroll_marker" })
        {
            const auto* part = menu.find(std::string("dialog_scroll_bar/") + arrow);
            ASSERT_NE(part, nullptr) << arrow;
            EXPECT_FALSE(menu.value(*part, "filename").empty()) << arrow;
            EXPECT_TRUE(std::isfinite(menu.number(*part, "y"))) << arrow;
        }
    }

    TEST_P(InstalledOblivionMenus, DialogueShortcutNamesTheFocusedServiceAndClearsForTopics)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/dialog/dialog_menu.xml");
        const auto* hint = menu.find("dialog_hint_a");
        const auto* caption = menu.find("dialog_hint_a_text");
        const auto* button = menu.find("dialog_goodbye");
        ASSERT_NE(hint, nullptr);
        ASSERT_NE(caption, nullptr);
        ASSERT_NE(button, nullptr);
        for (const auto& [service, key] : { std::pair{ "dialog_persuade", "_persuade" },
                 { "dialog_barter", "_barter" }, { "dialog_spell_buy", "_buy_spell" }, { "dialog_repair", "_repair" },
                 { "dialog_training", "_train" }, { "dialog_recharge", "_recharge" } })
        {
            SCOPED_TRACE(service);
            menu.set(service, "mouseover", 1);
            menu.layout(1280, 960);
            EXPECT_FALSE(menu.visible(*hint));
            menu.setController(true);
            menu.layout(1280, 960);
            EXPECT_TRUE(menu.visible(*hint));
            EXPECT_FALSE(menu.string(key).empty());
            EXPECT_EQ(menu.value(*caption, "string"), menu.string(key));
            EXPECT_TRUE(menu.value(*button, "filename").ends_with("xbox_dialog_button_goodbye.dds"));
            menu.set(service, "mouseover", 0);
            menu.layout(1280, 960);
            EXPECT_FALSE(menu.visible(*hint));
            menu.setController(false);
        }
    }

    TEST_P(InstalledOblivionMenus, SpellAndActiveEffectNamesLeaveRoomForTheirVisibleColumns)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/main/magic_menu.xml");
        ASSERT_NE(menu.instantiate("magic_item_template", "magic_list_contents", "row"), nullptr);
        menu.layout(1280, 960);
        const auto read = [&](std::string_view name, std::string_view trait) {
            const auto* tile = menu.find("row/" + std::string(name));
            EXPECT_NE(tile, nullptr);
            return tile ? menu.number(*tile, trait) : 0.f;
        };
        using Oblivion::Ui::magicNameWidth;
        const auto start = read("magic_item_name", "x");
        const auto check = [&](float width, std::string_view column) {
            EXPECT_GT(width, 0);
            EXPECT_LT(start + width, read(column, "x") - read(column, "wrapwidth") / 2);
        };
        check(magicNameWidth(read, false, false, true), "magic_item_cost");
        check(magicNameWidth(read, false, true, false), "magic_item_duration");
        check(magicNameWidth(read, true, true, false), "magic_item_magnitude");
        EXPECT_EQ(magicNameWidth(read, false, false, false), 0);
    }

    TEST_P(InstalledOblivionMenus, UseInstalledUnitsWhenTheMasterOmitsMagicSentenceFragments)
    {
        using namespace Oblivion::Ui;
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/main/magic_menu.xml");
        if (menu.string("_magic") != "Magic" || menu.string("_spells") != "Spells")
        {
            EffectLabels localized;
            supplyEffectTerms(localized, manager, menu);
            EXPECT_TRUE(localized.mFeet.empty());
            EXPECT_TRUE(localized.mOn.empty());
            return;
        }
        EXPECT_EQ(effectivenessLabel(manager, menu), "Spell effectiveness:");
        EffectLabels labels;
        labels.mRanges[2] = "Target";
        labels.mSeconds[0] = "custom";
        supplyEffectTerms(labels, manager, menu);
        ESM4::SpellEffect fire{ ESM::fourCC("FIDG"), 20, 0, 0, ESM4::SpellEffect::Target, 0, {} };
        EXPECT_EQ(labels.describe("Fire", fire, 0, true), "Fire 20 pts on Target");
        fire.mMagnitude = 1;
        fire.mDuration = 5;
        fire.mArea = 10;
        EXPECT_EQ(labels.describe("Fire", fire, 0, true), "Fire 1 pt in 10 ft for 5 secs on Target");
        EXPECT_EQ(labels.mSeconds[0], "custom");
        labels.mFeet = "custom";
        supplyEffectTerms(labels, manager, menu);
        EXPECT_EQ(labels.mFeet, "custom");
    }

    TEST_P(InstalledOblivionMenus, ExtendMagicPopupUsingTheLastInstalledEffectRow)
    {
        VFS::Manager manager;
        manager.addArchive(std::make_unique<VFS::BsaArchive<Bsa::CompressedBSAFile>>(GetParam(), nullptr));
        manager.buildIndex();
        TileMenu menu(manager, "menus/main/magic_popup_menu.xml");
        const auto* original = menu.find("magicpop_effect_8");
        ASSERT_NE(original, nullptr);
        menu.set(*original, "user0", "8");
        menu.set(*original, "visible", "1");
        menu.layout(1280, 960);
        ASSERT_FALSE(menu.visible(*original));
        ASSERT_EQ(menu.instantiate("magicpop_effect_8", "magicpop_background", "other"), nullptr);
        for (int i = 9; i <= 12; ++i)
        {
            const auto name = "magicpop_effect_" + std::to_string(i);
            const auto* row = menu.instantiate("magicpop_effect_8", "magicpop_contents", name);
            ASSERT_NE(row, nullptr);
            ASSERT_EQ(menu.parent(*row), menu.parent(*original));
            EXPECT_TRUE(menu.visible(*row));
            EXPECT_TRUE(menu.value(*row, "user0").empty());
            menu.set(*row, "user0", std::to_string(i));
        }
        menu.layout(1280, 960);
        for (int i = 9; i <= 12; ++i)
        {
            const auto prefix = "magicpop_effect_" + std::to_string(i) + "/magicpop_effect_8_";
            const auto* text = menu.find(prefix + "text");
            ASSERT_NE(text, nullptr);
            EXPECT_EQ(menu.value(*text, "string"), std::to_string(i));
            EXPECT_NE(menu.find(prefix + "icon"), nullptr);
            const auto* divider = menu.find(prefix + "divider");
            ASSERT_NE(divider, nullptr);
            EXPECT_EQ(menu.value(*divider, "filename"), menu.value(*menu.find("magicpop_effect_8_divider"), "filename"));
        }
        EXPECT_EQ(menu.value(*menu.find("magicpop_effect_8_text"), "string"), "8");
    }

    TEST(OblivionTiles, PrefabsForwardReferencesAndDynamicTextMetrics)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect><_key> Test </_key></rect>";
            if (path == "menus/prefabs/test.xml")
                return R"xml(<width><copy src="child(label)" trait="width"/><add>4</add></width>
                    <text name="label"><string><copy src="parent()" trait="string"/></string></text>)xml";
            return R"xml(<menu name="root">
                <rect name="one"><x><copy src="screen()" trait="width"/><sub src="TWO" trait="width"/></x></rect>
                <rect name="two"><include src="test.xml"/><string><copy src="strings()" trait="_key"/></string></rect>
                </menu>)xml";
        }, "test");
        auto measure = [&](const auto& tile) {
            return std::pair{ 10.f * menu.value(tile, "string").size(), 20.f };
        };
        menu.layout(100, 100, measure);
        ASSERT_TRUE(menu.find("one"));
        EXPECT_EQ(menu.number(*menu.find("one"), "x"), 56);
        menu.set("two", "string", "X");
        menu.layout(200, 100, measure);
        EXPECT_EQ(menu.number(*menu.find("one"), "x"), 186);
    }

    TEST(OblivionTiles, RepeatedPrefabsCanBeAddressedThroughTheirParents)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            if (path == "menus/prefabs/scroll.xml")
                return R"xml(<rect name="thumb"><y><copy src="parent()" trait="user1"/></y></rect>)xml";
            return R"xml(<menu name="root"><rect name="first"><include src="scroll.xml"/></rect>
                <rect name="second"><include src="scroll.xml"/></rect></menu>)xml";
        }, "test");
        menu.set("first", "user1", 3);
        menu.set("second", "user1", 5);
        menu.layout(1280, 960);
        ASSERT_TRUE(menu.find("first/thumb"));
        ASSERT_TRUE(menu.find("second/thumb"));
        EXPECT_EQ(menu.find("thumb"), menu.find("first/thumb"));
        EXPECT_EQ(menu.number(*menu.find("first/thumb"), "y"), 3);
        EXPECT_EQ(menu.number(*menu.find("second/thumb"), "y"), 5);
    }

    TEST(OblivionTiles, ConditionalJustificationPreservesSymbolicAlignment)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="root"><justify>
                <copy>&center;</copy><onlynotif src="me()" trait="user0"/>
                <add><copy>&left;</copy><onlyif src="me()" trait="user0"/></add>
                </justify></menu>)xml";
        }, "test");
        menu.layout(100, 100);
        EXPECT_EQ(menu.value(menu.root(), "justify"), "center");
        menu.set("root", "user0", 2);
        menu.layout(100, 100);
        EXPECT_EQ(menu.value(menu.root(), "justify"), "left");
    }

    TEST(OblivionTiles, ConditionsClampsAndCyclicReferences)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="root">
                <visible><copy src="me()" trait="user0"/><gt>0</gt></visible>
                <width><copy src="me()" trait="user0"/><min>1</min><mul>163</mul></width>
                <x><copy src="me()" trait="x"/><add>4</add></x>
                <y><copy>10</copy><onlyif src="me()" trait="visible"/></y></menu>)xml";
        }, "test");
        menu.layout(100, 100);
        EXPECT_FALSE(menu.visible(menu.root()));
        EXPECT_EQ(menu.number(menu.root(), "y"), 0);
        EXPECT_EQ(menu.number(menu.root(), "x"), 4);
        menu.set("root", "user0", 1.5f);
        menu.layout(100, 100);
        EXPECT_TRUE(menu.visible(menu.root()));
        EXPECT_EQ(menu.number(menu.root(), "width"), 163);
        EXPECT_EQ(menu.number(menu.root(), "y"), 10);
    }

    TEST(OblivionTiles, RejectsRecursiveIncludes)
    {
        const auto load = [](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            if (path == "test")
                return R"(<menu><include src="loop.xml"/></menu>)";
            return R"(<include src="loop.xml"/>)";
        };
        EXPECT_THROW(TileMenu(load, "test"), std::runtime_error);
    }

    TEST(OblivionTiles, ControllerShortcutsSelectDesktopButtonArt)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="root"><user20>&xbuttonb;</user20>
                <_style_1>desktop</_style_1><_style_2>pad</_style_2>
                <filename><copy src="me()" trait="user20"/><min>2</min>
                    <copy src="me()" trait="_style_"/></filename></menu>)xml";
        }, "test");
        menu.layout(1280, 960);
        EXPECT_EQ(menu.value(menu.root(), "filename"), "desktop");
    }

    TEST(OblivionTiles, JournalFocusTracksOnlyTheVisiblePartOfAScrolledRow)
    {
        TileMenu menu([](std::string_view path) {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="page"><rect name="book"><x>50</x><locus>2</locus>
                <rect name="window"><locus>2</locus><clipwindow>2</clipwindow>
                  <x>25</x><y>165</y><width>1060</width><height>460</height>
                  <rect name="pane"><locus>2</locus><y>-400</y>
                    <rect name="row"><y>350</y><focusinset>5</focusinset>
                      <width>1068</width><height>180</height></rect>
                  </rect>
                </rect></rect></menu>)xml";
        }, "test");
        const auto* row = menu.find("row");
        ASSERT_NE(row, nullptr);
        const auto focus = [&](int offset) {
            menu.set("pane", "y", -offset);
            menu.layout(1280, 960);
            return menu.focusBox(*row);
        };
        const auto top = focus(400);
        ASSERT_TRUE(top);
        EXPECT_EQ(top->mLeft, 80);
        EXPECT_EQ(top->mTop, 170);
        EXPECT_EQ(top->mWidth, 1050);
        EXPECT_EQ(top->mHeight, 120);
        const auto bottom = focus(0);
        ASSERT_TRUE(bottom);
        EXPECT_EQ(bottom->mTop, 520);
        EXPECT_EQ(bottom->mHeight, 100);
        EXPECT_FALSE(focus(525));
        EXPECT_FALSE(focus(600));
        menu.set("book", "visible", 1);
        EXPECT_FALSE(focus(350));
    }

    TEST(OblivionTiles, TemplateInstancesKeepIndependentBindings)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="root"><rect name="list">
                <template name="entry"><text name="label">
                <string><copy src="me()" trait="user0"/></string></text></template>
                </rect></menu>)xml";
        }, "test");
        ASSERT_TRUE(menu.find("list"));
        EXPECT_TRUE(menu.children(*menu.find("list")).empty());
        auto* first = menu.instantiate("entry", "list", "first");
        auto* second = menu.instantiate("entry", "list", "second");
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        EXPECT_EQ(menu.instantiate("entry", "list", "first"), nullptr);
        menu.set("first", "user0", "A");
        menu.set("second", "user0", "B");
        menu.layout(1280, 960);
        EXPECT_EQ(menu.value(*first, "string"), "A");
        EXPECT_EQ(menu.value(*second, "string"), "B");
    }

    TEST(OblivionTiles, TemplateChildrenResolveWithinEachRow)
    {
        TileMenu menu([](std::string_view path) -> std::string {
            if (path == "menus/strings.xml")
                return "<rect/>";
            return R"xml(<menu name="panel"><user0>3</user0>
                <template name="row"><rect name="item">
                  <rect name="icon"><width><copy src="me" trait="user1"/></width></rect>
                  <text name="label"><x><copy src="icon" trait="width"/><add src="panel" trait="user0"/></x></text>
                </rect></template></menu>)xml";
        }, "test");
        ASSERT_TRUE(menu.instantiate("ROW", "panel", "first"));
        ASSERT_TRUE(menu.instantiate("row", "panel", "second"));
        menu.set("first/icon", "user1", 12);
        menu.set("second/icon", "user1", 34);
        menu.layout(1280, 960);
        ASSERT_TRUE(menu.find("first/label"));
        ASSERT_TRUE(menu.find("second/label"));
        EXPECT_EQ(menu.number(*menu.find("first/label"), "x"), 15);
        EXPECT_EQ(menu.number(*menu.find("second/label"), "x"), 37);
        menu.reset("second/icon", "user1");
        menu.layout(1280, 960);
        EXPECT_EQ(menu.number(*menu.find("first/label"), "x"), 15);
        EXPECT_EQ(menu.number(*menu.find("second/label"), "x"), 3);
    }
}
