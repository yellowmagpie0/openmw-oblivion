#include <games/oblivion/rules/books.hpp>
#include <games/oblivion/rules/locklevels.hpp>
#include <games/oblivion/rules/water.hpp>
#include <games/oblivion/ui/calendartext.hpp>
#include <games/oblivion/ui/effecttext.hpp>
#include <games/oblivion/ui/locktext.hpp>
#include <games/oblivion/ui/menubackground.hpp>
#include <games/oblivion/ui/oblivionui.hpp>
#include <games/oblivion/ui/questtext.hpp>
#include <games/oblivion/ui/servicetext.hpp>
#include <components/testing/util.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <gtest/gtest.h>

namespace
{
    TEST(OblivionUi, ServiceRanksUseTrainingCeilingsAndPlayerSkillThresholds)
    {
        using Oblivion::Ui::serviceRank;
        const std::array<std::string, 5> ranks{ "Novice", "Apprentice", "Journeyman", "Expert", "Master" };
        EXPECT_EQ(serviceRank(ranks, 24), "Novice");
        EXPECT_EQ(serviceRank(ranks, 25), "Apprentice");
        EXPECT_EQ(serviceRank(ranks, 40), "Apprentice");
        EXPECT_EQ(serviceRank(ranks, 70), "Journeyman");
        EXPECT_EQ(serviceRank(ranks, 75), "Expert");
        EXPECT_EQ(serviceRank(ranks, 100), "Master");
        EXPECT_EQ(serviceRank({}, 70), "70");
    }

    TEST(OblivionUi, HaggleRatesRetainPercentagesWithoutAnAvailableSuffix)
    {
        using Oblivion::Ui::tradeRate;
        EXPECT_EQ(tradeRate("Buying Items at", 191, "of value"), "Buying Items at 191 % of value");
        EXPECT_EQ(tradeRate("Selling Items at", 34, "of value"), "Selling Items at 34 % of value");
        EXPECT_EQ(tradeRate("Selling Items at", 34, {}), "Selling Items at 34%");
    }

    TEST(OblivionUi, MerchantQuestionsUseTheOrderedCountAndTotal)
    {
        using Oblivion::Ui::tradeQuestion;
        EXPECT_EQ(tradeQuestion("Buy", "Iron Mace", 1, "for", "33 gold"), "Buy Iron Mace for 33 gold?");
        EXPECT_EQ(tradeQuestion("Buy", "Iron Arrow", 229, "for", "458 gold"), "Buy 229 Iron Arrow for 458 gold?");
        EXPECT_EQ(tradeQuestion("Sell", "Iron Dagger", 5, "for", "15 gold"), "Sell 5 Iron Dagger for 15 gold?");
    }

    TEST(OblivionUi, TakeBlankSpellScrollsDirectlyAndReadNotes)
    {
        ESM4::Book book{};
        book.mData.flags = ESM4::Book::Flag_Scroll;
        EXPECT_FALSE(Oblivion::takeSpellScrollDirectly(book));
        book.mEnchantment = ESM::FormId{ 0x123, 0 };
        EXPECT_TRUE(Oblivion::takeSpellScrollDirectly(book));
        book.mText = " \r\n";
        EXPECT_TRUE(Oblivion::takeSpellScrollDirectly(book));
        book.mText = "<IMG SRC='page.dds'>";
        EXPECT_FALSE(Oblivion::takeSpellScrollDirectly(book));
        book.mText.clear();
        book.mData.flags |= ESM4::Book::Flag_NoTake;
        EXPECT_FALSE(Oblivion::takeSpellScrollDirectly(book));
        book.mData.flags = 0;
        EXPECT_FALSE(Oblivion::takeSpellScrollDirectly(book));
    }

    TEST(OblivionUi, MovementTutorialExpandsCurrentKeysAndModifierSides)
    {
        using Oblivion::Ui::movementInstruction;
        EXPECT_EQ(movementInstruction("push", "W"), "push W");
        EXPECT_EQ(movementInstruction("push", "Left Shift"), "push L-Shift");
        EXPECT_EQ(movementInstruction("push", "Right Alt"), "push R-Alt");
        EXPECT_EQ(movementInstruction("push", "Left Arrow"), "push Left Arrow");
        EXPECT_EQ(movementInstruction("", "Space"), "Space");
        EXPECT_EQ(movementInstruction("push", ""), "");
    }

    TEST(OblivionUi, QuestTrackingUsesTheTutorialActionWithoutTheMapInstructions)
    {
        using Entry = ESM4::Quest::JournalEntry;
        std::array entries{ Entry{ 95, 0, "A. Select a quest and press X", {} },
            Entry{ 96, 0, "B. Select an active quest and press X", {} } };
        EXPECT_EQ(Oblivion::Ui::questTrackingLabel(entries), "Select an active quest");
        EXPECT_EQ(Oblivion::Ui::questTrackingLabel(entries, "Make this my"), "Make this my active quest");
        entries[1].mText = "B. Select an active quest";
        EXPECT_TRUE(Oblivion::Ui::questTrackingLabel(entries, "Make this my").empty());
        entries[1].mText = "B. Select an item and press X";
        EXPECT_TRUE(Oblivion::Ui::questTrackingLabel(entries).empty());
    }

    TEST(OblivionUi, CompletionWithoutAnAuthoredNoteDoesNotOpenABlankDialog)
    {
        using Entry = ESM4::Quest::JournalEntry;
        const std::array entries{ Entry{ 90, 0, "a", {} }, Entry{ 100, Entry::CompleteQuest, {}, {} },
            Entry{ 100, 0, " \r\n", {} }, Entry{ 90, 0, "b", {} }, Entry{ 90, 0, {}, {} },
            Entry{ 90, Entry::CompleteQuest, "c", {} } };
        using Oblivion::Ui::questNotifications;
        EXPECT_TRUE(questNotifications(entries, 100, std::array{ 0u, 1u }).empty());
        EXPECT_TRUE(questNotifications(entries, 90, {}).empty());
        EXPECT_EQ(questNotifications(entries, 90, std::array{ 0u, 2u, 3u }), (std::vector<std::string>{ "a", "c" }));
        EXPECT_EQ(questNotifications(entries, 90, std::array{ 3u }), std::vector<std::string>{ "c" });
    }

    TEST(OblivionUi, LockDifficultyIncludesEachThresholdAndUsesOverrides)
    {
        const auto defaults = [](std::string_view, int value) { return value; };
        constexpr std::array levels{ 7, 20, 40, 80, 99 };
        for (int i = 0; i < static_cast<int>(levels.size()); ++i)
        {
            EXPECT_EQ(Oblivion::Lockpick::difficulty(levels[i], defaults), i);
            EXPECT_EQ(Oblivion::Lockpick::difficulty(levels[i] + 1, defaults), i + 1);
        }
        const auto harder = [](std::string_view name, int value) { return name == "iLockLevelMaxEasy" ? 16 : value; };
        EXPECT_EQ(Oblivion::Lockpick::difficulty(16, harder), 1);
        EXPECT_EQ(Oblivion::Lockpick::difficulty(17, harder), 2);
    }

    TEST(OblivionUi, OpenAndLockEffectsUseTheSameDifficultyAsTheTarget)
    {
        using namespace Oblivion::Ui;
        OpenScrollNames names{ "Open Very Easy Lock", "Open Easy Lock", "Open Average Lock", "Open Hard Lock",
            "Open Very Hard Lock" };
        EXPECT_EQ(scrollDifficulty(names, 0, false), "Very Easy");
        EXPECT_EQ(scrollDifficulty(names, 4, true), "Very Hard Lock");
        EXPECT_TRUE(scrollDifficulty(names, 5, true).empty());
        EffectLabels labels;
        labels.mRanges[ESM4::SpellEffect::Target] = "Target";
        labels.mOn = "on";
        labels.mPoints[1] = "pts";
        ESM4::SpellEffect effect{ ESM::fourCC("OPEN"), 20, 0, 0, ESM4::SpellEffect::Target, 0, {} };
        EXPECT_EQ(labels.describe("Open", effect, 0, true, scrollDifficulty(names, 1, true)), "Open Easy Lock on Target");
        effect.mId = ESM::fourCC("LOCK");
        EXPECT_EQ(labels.describe("Lock", effect, 0, false, scrollDifficulty(names, 1, true)), "Lock Easy Lock");
        EXPECT_EQ(labels.describe("Lock", effect, ESM4::EffectProfile::NoMagnitude, false, "Easy"), "Lock");
        names[3] = "Different";
        EXPECT_TRUE(scrollDifficulty(names, 1, false).empty());
    }

    TEST(OblivionUi, WaitAtTheSurfaceAndDistinguishDivingFromFalling)
    {
        using Oblivion::waitLocationError;
        EXPECT_TRUE(waitLocationError(false, false, false).empty()); // wading
        EXPECT_TRUE(waitLocationError(false, true, false).empty());
        EXPECT_TRUE(waitLocationError(true, true, false).empty()); // floating
        EXPECT_EQ(waitLocationError(true, false, false), "sNoWaitWhileFalling");
        EXPECT_EQ(waitLocationError(true, true, true), "sNoWaitUnderWater");
        EXPECT_EQ(waitLocationError(false, true, true), "sNoWaitUnderWater");
    }

    TEST(OblivionUi, WaitLabelReusesTheTranslatedSaveActions)
    {
        using Oblivion::Ui::waitLabel;
        EXPECT_EQ(waitLabel("Rest", "Save on Rest:", "Save on Wait:"), "Wait");
        EXPECT_EQ(waitLabel("R", "R — X", "W — X"), "W");
        EXPECT_EQ(waitLabel("R", "X", "Y"), "R");
        EXPECT_EQ(waitLabel("R", "X R:", "X :"), "R");
        EXPECT_EQ(waitLabel("R", "X R:", "Y W:"), "R");
    }

    TEST(OblivionUi, TimeUsesInstalledPeriodMarkersAndHandlesMidnightAndNoon)
    {
        using Oblivion::Ui::clockTime;
        constexpr std::string_view order = "6:00 AA, 1:00 BB.";
        EXPECT_EQ(clockTime(0, order), "12:00 bb");
        EXPECT_EQ(clockTime(719, order), "11:59 bb");
        EXPECT_EQ(clockTime(720, order), "12:00 aa");
        EXPECT_EQ(clockTime(1439, order), "11:59 aa");
        EXPECT_EQ(clockTime(775, {}), "12:55");
        EXPECT_EQ(clockTime(86, "1:26 PM"), "01:26");
        EXPECT_EQ(clockTime(1380, "1:26 PM, 2:23 PM"), "23:00");
    }

    TEST(OblivionUi, CalendarUsesOnlyTheEraFromTheDatedHeading)
    {
        using Oblivion::Ui::eraPrefix;
        EXPECT_EQ(eraPrefix("<font face=5>\n2 Month 3E431<BR>"), "3E");
        EXPECT_EQ(eraPrefix("<br>13 Month 4G125"), "4G");
        EXPECT_TRUE(eraPrefix("<br>1 Month 433").empty());
        EXPECT_TRUE(eraPrefix("<br>1 Month 4E").empty());
        EXPECT_TRUE(eraPrefix({}).empty());
    }

    TEST(OblivionUi, JournalUsesTheDatedExamplesAndHandlesTeensAndMissingText)
    {
        using namespace Oblivion::Ui;
        for (int day : { 1, 21, 31 })
            EXPECT_EQ(ordinalExample(day), 1);
        for (int day : { 2, 22 })
            EXPECT_EQ(ordinalExample(day), 2);
        for (int day : { 3, 23 })
            EXPECT_EQ(ordinalExample(day), 23);
        for (int day : { 4, 10, 11, 12, 13, 20, 27, 30 })
            EXPECT_EQ(ordinalExample(day), 8);
        EXPECT_EQ(dayEnding("12th of Month, 2nd of Month", 2), "nd of ");
        EXPECT_EQ(dayEnding("23rd of Month", 23), "rd of ");
        EXPECT_EQ(dayEnding("1ab cd Name", 1), "ab cd ");
        EXPECT_TRUE(dayEnding("8th of", 8).empty());
        EXPECT_TRUE(dayEnding("18th of Name", 8).empty());
        EXPECT_TRUE(dayEnding("Month 8, Year", 8).empty());
    }

    TEST(OblivionUi, WorldTintFollowsPlayerPagesAndLockpicking)
    {
        using namespace MWGui;
        using Oblivion::Ui::menuTint;
        for (const auto mode : { GM_None, GM_Dialogue, GM_Persuasion, GM_Barter, GM_Race, GM_Review, GM_Loading,
                 GM_LoadingWallpaper, GM_MerchantRepair, GM_Training, GM_SpellBuying, GM_SpellCreation })
            EXPECT_EQ(menuTint(mode, false), osg::Vec3f());
        EXPECT_EQ(menuTint(GM_Recharge, false, true), osg::Vec3f());
        EXPECT_EQ(menuTint(GM_Barter, true), osg::Vec3f());
        for (const auto mode : { GM_Name, GM_Birth, GM_Class, GM_ClassGenerate, GM_ClassPick, GM_ClassCreate,
                 GM_Levelup })
        {
            EXPECT_EQ(menuTint(mode, false), osg::Vec3f());
            EXPECT_EQ(menuTint(mode, true), osg::Vec3f());
        }
        const auto tint = menuTint(GM_None, true);
        EXPECT_EQ(menuTint(GM_Class, false, false, true), tint);
        EXPECT_EQ(menuTint(GM_Birth, false, false, true), osg::Vec3f());
        for (const auto mode : { GM_Inventory, GM_Journal, GM_Rest, GM_MainMenu, GM_Container, GM_Alchemy, GM_Repair,
                 GM_Recharge, GM_Enchanting })
            EXPECT_EQ(menuTint(mode, false), tint);
        EXPECT_EQ(menuTint(GM_Container, true, false, true), tint);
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
        EXPECT_EQ(labels.describe("Fire", effect, 0, true), "Fire 6 A: 12 D: 3 R2");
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
        EXPECT_EQ(labels.describe("F", effect, 0, true), "F 1 pt in 3 ft for 5 secs on R1");
        effect.mDuration = 1;
        effect.mMagnitude = 3;
        effect.mArea = 0;
        EXPECT_EQ(labels.describe("F", effect, 0, true), "F 3 pts for 1 sec on R1");
        EXPECT_EQ(labels.describe("L", effect, 0x80001872, false), "L 3 ft for 1 sec");
    }

    TEST(OblivionUi, MagicUnitsUseLoadedResistanceFlagsWithoutChangingTheMaster)
    {
        using namespace Oblivion::Ui;
        EffectLabels labels;
        labels.mPoints[1] = "pts";
        labels.mPercent = "%";
        ESM4::EffectSetting setting{};
        setting.mEffectCode = ESM::fourCC("RSFI");
        setting.mData.emplace().mFlags = 0x01001872;
        ESM4::SpellEffect effect{ *setting.mEffectCode, 100, 0, 0, ESM4::SpellEffect::Self, 0, {} };
        EXPECT_EQ(labels.describe("X", effect, effectDisplayFlags(setting), false), "X 100 pts");
        setting.preparePassiveValueModifierDefinition();
        EXPECT_EQ(labels.describe("X", effect, effectDisplayFlags(setting), false), "X 100 %");
        EXPECT_EQ(setting.mData->mFlags, 0x01001872u);
    }

    TEST(OblivionUi, MagicUnitsFollowEffectFlagsAndScaleCommandLevels)
    {
        Oblivion::Ui::EffectLabels labels;
        labels.mLevel = "limit";
        labels.mPercent = "pct";
        labels.mFeet = "ft";
        labels.mPoints = { "pt", "pts" };
        ESM4::SpellEffect effect{ ESM::fourCC("CHML"), 25, 0, 0, ESM4::SpellEffect::Self, 0, {} };
        // Winning DATA flags from the stock master. Test overrides on the
        // same effect code as well as the ordinary Chameleon case.
        EXPECT_EQ(labels.describe("X", effect, 0x0100187a, false), "X 25 pct");
        EXPECT_EQ(labels.describe("X", effect, 0x01001872, false), "X 25 pts");
        EXPECT_EQ(labels.describe("X", effect, 0x81001812, false), "X 25 ft");
        EXPECT_EQ(labels.describe("X", effect, 0x41001c66, false), "X limit 6");
        labels.mLevelMultiplier = 0.5f;
        EXPECT_EQ(labels.describe("X", effect, 0x40001c62, false), "X limit 12");
        EXPECT_EQ(labels.describe("X", effect, 0xc0000008, false), "X 25 pct");
        EXPECT_EQ(labels.describe("X", effect, 0xc0000108, false), "X");
        labels.mPercent.clear();
        EXPECT_EQ(labels.describe("X", effect, 0x8, false), "X 25 %");
        effect.mMagnitude = 0;
        EXPECT_EQ(labels.describe("X", effect, 0x8, false), "X");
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
        ASSERT_EQ(files.size(), 130);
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
        TestingOpenMW::VFSTestFile mask("native mask");
        TestingOpenMW::VFSTestFile marker("native marker");
        vfs.addArchive(Resource::makeOblivionUiArchive(vfs));
        VFS::FileMap files;
        files.emplace(VFS::Path::Normalized("textures/target.dds"), &override);
        files.emplace(VFS::Path::Normalized("textures/menus/icons/weapons/handtohand.dds"), &icon);
        files.emplace(VFS::Path::Normalized("textures/menus/misc/cursor.dds"), &icon);
        files.emplace(VFS::Path::Normalized("textures/menus/focus/focus_center_x4.dds"), &mask);
        files.emplace(VFS::Path::Normalized("textures/menus/dialog/dialog_selection_cut.dds"), &marker);
        vfs.addArchive(std::make_unique<Overlay>(std::move(files)));
        vfs.buildIndex();
        const auto read = [&vfs](VFS::Path::NormalizedView path) {
            auto stream = vfs.get(path);
            return std::string(std::istreambuf_iterator<char>(*stream), std::istreambuf_iterator<char>());
        };
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/target.dds")), "mod texture");
        EXPECT_EQ(read(VFS::Path::NormalizedView("icons/k/stealth_handtohand.dds")), "native icon");
        EXPECT_EQ(read(VFS::Path::NormalizedView("icons/weapons/handtohand.dds")), "native icon");
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/tx_cursor.dds")), "native icon");
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/menus/shared/shared_white.dds")), "native mask");
        EXPECT_EQ(read(VFS::Path::NormalizedView("textures/dialog/dialog_selection_cut.dds")), "native marker");
        EXPECT_TRUE(vfs.exists(VFS::Path::NormalizedView("textures/menu_bar_gray.dds")));
        EXPECT_THROW(read(VFS::Path::NormalizedView("textures/unknown.dds")), std::runtime_error);
    }
}
