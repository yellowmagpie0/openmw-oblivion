#include <games/oblivion/ui/tilemenu.hpp>

#include <gtest/gtest.h>

namespace
{
    using Oblivion::Ui::TileMenu;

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
}
