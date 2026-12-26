#include "apps/openmw/mwworld/worldmodel.hpp"
#include <components/esm3/readerscache.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadpack.hpp>
#include <zlib.h>
#include <components/esm4/loadland.hpp>
#include <components/esm4/loadlscr.hpp>
#include "apps/openmw/mwmechanics/spelllist.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <span>
#include <optional>
#include <sstream>
#include <type_traits>

#include <boost/program_options/options_description.hpp>
#include <boost/program_options/variables_map.hpp>

#include <components/esm/defs.hpp>
#include <components/esm/records.hpp>
#include <components/esm/typetraits.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/typetraits.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm4/readerutils.hpp>
#include <games/oblivion/rules/idletree.hpp>
#include <components/files/configurationmanager.hpp>
#include <components/files/conversion.hpp>
#include <components/loadinglistener/loadinglistener.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/testing/util.hpp>

#include "apps/openmw/mwworld/esmstore.hpp"
#include "apps/openmw/mwworld/manualref.hpp"
#include "apps/openmw/mwclass/armor.hpp"
#include "apps/openmw/mwclass/weapon.hpp"
#include "apps/openmw/mwclass/misc.hpp"
#include "apps/openmw/mwclass/lockpick.hpp"
#include "apps/openmw/mwclass/repair.hpp"

static Loading::Listener dummyListener;

TEST(MWWorldStoreTest, tes4IdleStoreLoadsNativeRecordIntoRuntimeHierarchy)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto subrecord = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size()))
            + bytes(std::uint32_t{ 0 }) + bytes(id) + bytes(std::uint32_t{ 0 }) + data;
    };
    const auto header = record(ESM4::REC_TES4, 0,
        subrecord(ESM::fourCC("HEDR"), bytes(1.0f) + bytes(std::uint32_t{ 2 }) + bytes(std::uint32_t{ 0x800 })));
    const auto payload = subrecord(ESM::fourCC("EDID"), std::string("NativeIdle\0", 11))
        + subrecord(ESM::fourCC("ANAM"), std::string(1, '\x04'))
        + subrecord(ESM::fourCC("DATA"), bytes(std::uint32_t{ 0 }) + bytes(std::uint32_t{ 0 }));
    auto stream = std::make_unique<std::stringstream>(
        header + record(ESM4::REC_IDLE, 0x1234, payload), std::ios::in | std::ios::binary);
    ESM4::Reader reader(std::move(stream), "memory.esm", nullptr, nullptr, true);
    MWWorld::ESMStore store;
    store.loadESM4(reader, &dummyListener);
    const auto key = ESM::FormKey::content("memory.esm", 0x1234);
    const auto* idle = store.search<ESM4::IdleAnimation>(key);
    ASSERT_NE(idle, nullptr);
    EXPECT_EQ(idle->mEditorId, "NativeIdle");
    EXPECT_EQ(idle->mAnimationGroup, 4);
    const std::vector<const ESM4::IdleAnimation*> records{ idle };
    const ESM4::IdleTree tree(records);
    EXPECT_EQ(tree.select([](const auto&) { return true; }, [](const auto&) { return true; }), idle);
}

TEST(MWWorldStoreTest, tes4CombatStylesUseWinningMasterKeysAndDeletionTombstones)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{ { "base.esm", 0 }, { "other.esm", 1 }, { "patch.esp", 2 } };
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, unsigned char chance, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{ 1 }) + bytes(std::uint32_t{ 0x900 }));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        std::string standard(124, '\0');
        standard[37] = chance;
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("CSTD"), standard);
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_CSTY, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 25, false);
    load("other.esm", {}, 0x800, 50, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::CombatStyle>(base), nullptr);
    ASSERT_NE(store.search<ESM4::CombatStyle>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::CombatStyle>(base)->mStandard->mAttackChance, 25);
    // The file's master order differs from global load order.
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 75, false);
    EXPECT_EQ(store.search<ESM4::CombatStyle>(base)->mStandard->mAttackChance, 75);
    EXPECT_EQ(store.search<ESM4::CombatStyle>(other)->mStandard->mAttackChance, 50);
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::CombatStyle>(base), nullptr);
    EXPECT_NE(store.search<ESM4::CombatStyle>(other), nullptr);
}

TEST(MWWorldStoreTest, tes4EffectShadersUseWinningMasterKeysAndDeletionTombstones)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{ { "base.esm", 0 }, { "other.esm", 1 }, { "patch.esp", 2 } };
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, unsigned char chance, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{ 1 }) + bytes(std::uint32_t{ 0x900 }));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        std::string standard(96, '\0');
        standard[0] = chance;
        const std::string editor = (masters.empty() ? name : masters.back()) == "base.esm"
            ? "ShaderBase" : "ShaderOther";
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("EDID"), editor + '\0')
            + sub(ESM::fourCC("DATA"), standard);
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_EFSH, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 25, false);
    load("other.esm", {}, 0x800, 50, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::EffectShader>(base), nullptr);
    ASSERT_NE(store.search<ESM4::EffectShader>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::EffectShader>(base)->mData->mFlags, 25);
    EXPECT_EQ(store.search<ESM4::EffectShader>(base)->mFormKey, base);
    EXPECT_EQ(store.search<ESM4::EffectShader>(other)->mFormKey, other);
    EXPECT_EQ(store.findEsm4FormKey("ShaderBase"), std::optional{base});
    // The file's master order differs from global load order.
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 75, false);
    EXPECT_EQ(store.search<ESM4::EffectShader>(base)->mData->mFlags, 75);
    EXPECT_EQ(store.search<ESM4::EffectShader>(base)->mFormKey, base);
    EXPECT_EQ(store.findEsm4FormKey("ShaderBase"), std::optional{base});
    EXPECT_EQ(store.search<ESM4::EffectShader>(other)->mData->mFlags, 50);
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::EffectShader>(base), nullptr);
    EXPECT_FALSE(store.findEsm4FormKey("ShaderBase"));
    EXPECT_EQ(store.findEsm4FormKey("ShaderOther"), std::optional{other});
    EXPECT_NE(store.search<ESM4::EffectShader>(other), nullptr);
}

TEST(MWWorldStoreTest, tes4FactionsResolveRelationshipsThroughWinningMasterKeysAndDeletion)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{ { "base.esm", 0 }, { "other.esm", 1 }, { "patch.esp", 2 } };
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, float multiplier, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{ 1 }) + bytes(std::uint32_t{ 0x900 }));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("DATA"), std::string(1, '\x04'))
            + sub(ESM::fourCC("CNAM"), bytes(multiplier))
            + sub(ESM::fourCC("XNAM"), bytes(std::uint32_t{0x800}) + bytes(std::int32_t{-25}));
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_FACT, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 1.f, false);
    load("other.esm", {}, 0x800, 2.f, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Faction>(base), nullptr);
    ASSERT_NE(store.search<ESM4::Faction>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::Faction>(base)->mCrimeMultiplier.value(), 1.f);
    // The file's master order differs from global load order.
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 3.f, false);
    EXPECT_EQ(store.search<ESM4::Faction>(base)->mCrimeMultiplier.value(), 3.f);
    EXPECT_EQ(store.search<ESM4::Faction>(other)->mCrimeMultiplier.value(), 2.f);
    const auto& relations = store.search<ESM4::Faction>(base)->mRelationships;
    ASSERT_EQ(relations.size(), 1);
    EXPECT_EQ(relations[0].mFaction, other);
    EXPECT_EQ(relations[0].mModifier, -25);
    EXPECT_TRUE(store.search<ESM4::Faction>(base)->has(ESM4::FactionFlag::SpecialCombat));
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::Faction>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Faction>(other), nullptr);
}

TEST(MWWorldStoreTest, tes4TypedStoreMaintainsStableAndRuntimeIdentityTogether)
{
    MWWorld::Store<ESM4::Static> store;
    ESM4::Static base;
    base.mId = ESM::FormId{ 0x123, 2 };
    base.mEditorId = "Base";
    const ESM::FormKey key = ESM::FormKey::content("Oblivion.esm", 0x123);

    ASSERT_NE(store.insertStatic(base, key), nullptr);
    ASSERT_NE(store.search(key), nullptr);
    EXPECT_EQ(store.search(key)->mEditorId, "Base");
    EXPECT_EQ(store.findFormKey(ESM::RefId(base.mId)), key);
    const MWWorld::Store<ESM4::Static> copy(store);
    ASSERT_NE(copy.search(key), nullptr);
    EXPECT_EQ(copy.search(key)->mEditorId, "Base");

    ESM4::Static runtime = base;
    runtime.mEditorId = "Runtime override";
    ASSERT_NE(store.insert(runtime, key), nullptr);
    EXPECT_EQ(store.search(key)->mEditorId, "Runtime override");
    const MWWorld::Store<ESM4::Static> copyWithDynamic(store);
    ASSERT_NE(copyWithDynamic.search(key), nullptr);
    EXPECT_EQ(copyWithDynamic.search(key)->mEditorId, "Base");
    store.clearDynamic();
    ASSERT_NE(store.search(key), nullptr);
    EXPECT_EQ(store.search(key)->mEditorId, "Base");

    EXPECT_THROW(store.insertStatic(base, ESM::FormKey::content("Knights.esp", 0x123)), std::logic_error);
    EXPECT_TRUE(store.eraseStatic(key));
    EXPECT_EQ(store.search(key), nullptr);
    EXPECT_EQ(store.findFormKey(ESM::RefId(base.mId)), std::nullopt);
}

TEST(MWWorldStoreTest, tes4CellStableInsertionAndDeletionMaintainSecondaryIndexes)
{
    MWWorld::Store<ESM4::Cell> store;
    ESM4::Cell cell;
    cell.mId = ESM::RefId::formIdRefId({ 0x456, 1 });
    cell.mParent = ESM::RefId::formIdRefId({ 0x100, 0 });
    cell.mEditorId = "StableCell";
    cell.mCellFlags = ESM4::CELL_Interior;
    const ESM::FormKey key = ESM::FormKey::content("Knights.esp", 0x456);

    ASSERT_NE(store.insertStatic(cell, key), nullptr);
    EXPECT_EQ(store.search(key), store.searchCellName("stablecell"));
    EXPECT_TRUE(store.eraseStatic(key));
    EXPECT_EQ(store.search(key), nullptr);
    EXPECT_EQ(store.searchCellName("StableCell"), nullptr);
}

/// Base class for tests of ESMStore that rely on external content files to produce the test results
struct ContentFileTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        readContentFiles();

        // load the content files
        int index = 0;
        ESM::Dialogue* dialogue = nullptr;
        for (const auto& mContentFile : mContentFiles)
        {
            ESM::ESMReader lEsm;
            lEsm.setEncoder(nullptr);
            lEsm.setIndex(index);
            lEsm.open(mContentFile);
            mEsmStore.load(lEsm, &dummyListener, dialogue);

            ++index;
        }

        mEsmStore.setUp();
    }

    void TearDown() override {}

    // read absolute path to content files from openmw.cfg
    void readContentFiles()
    {
        boost::program_options::variables_map variables;

        boost::program_options::options_description desc("Allowed options");
        auto addOption = desc.add_options();
        addOption("data",
            boost::program_options::value<Files::MaybeQuotedPathContainer>()
                ->default_value(Files::MaybeQuotedPathContainer(), "data")
                ->multitoken()
                ->composing());
        addOption("content",
            boost::program_options::value<std::vector<std::string>>()
                ->default_value(std::vector<std::string>(), "")
                ->multitoken()
                ->composing(),
            "content file(s): esm/esp, or omwgame/omwaddon");
        addOption("data-local",
            boost::program_options::value<Files::MaybeQuotedPathContainer::value_type>()->default_value(
                Files::MaybeQuotedPathContainer::value_type(), ""));
        Files::ConfigurationManager::addCommonOptions(desc);

        mConfigurationManager.readConfiguration(variables, desc, true);

        Files::PathContainer dataDirs, dataLocal;
        if (!variables["data"].empty())
        {
            dataDirs = asPathContainer(variables["data"].as<Files::MaybeQuotedPathContainer>());
        }

        Files::PathContainer::value_type local(
            variables["data-local"].as<Files::MaybeQuotedPathContainer::value_type>().u8string());
        if (!local.empty())
            dataLocal.push_back(local);

        mConfigurationManager.filterOutNonExistingPaths(dataDirs);
        mConfigurationManager.filterOutNonExistingPaths(dataLocal);

        if (!dataLocal.empty())
            dataDirs.insert(dataDirs.end(), dataLocal.begin(), dataLocal.end());

        Files::Collections collections(dataDirs);

        std::vector<std::string> contentFiles = variables["content"].as<std::vector<std::string>>();
        for (auto& contentFile : contentFiles)
        {
            if (!Misc::StringUtils::ciEndsWith(contentFile, ".omwscripts"))
                mContentFiles.push_back(collections.getPath(contentFile));
        }
    }

protected:
    Files::ConfigurationManager mConfigurationManager;
    MWWorld::ESMStore mEsmStore;
    std::vector<std::filesystem::path> mContentFiles;
};

/// Print results of the dialogue merging process, i.e. the resulting linked list.
TEST_F(ContentFileTest, dialogue_merging_test)
{
    if (mContentFiles.empty())
    {
        std::cout << "No content files found, skipping test" << std::endl;
        return;
    }

    const auto file = TestingOpenMW::outputFilePath("test_dialogue_merging.txt");
    std::ofstream stream(file);

    const MWWorld::Store<ESM::Dialogue>& dialStore = mEsmStore.get<ESM::Dialogue>();
    for (const auto& dial : dialStore)
    {
        stream << "Dialogue: " << dial.mId << std::endl;

        for (const auto& info : dial.mInfo)
        {
            stream << info.mId << std::endl;
        }
        stream << std::endl;
    }

    std::cout << "dialogue_merging_test successful, results printed to " << Files::pathToUnicodeString(file)
              << std::endl;
}

// Note: here we don't test records that don't use string names (e.g. Land, Pathgrid, Cell)
#define RUN_TEST_FOR_TYPES(func, arg1, arg2)                                                                           \
    func<ESM::Activator>(arg1, arg2);                                                                                  \
    func<ESM::Apparatus>(arg1, arg2);                                                                                  \
    func<ESM::Armor>(arg1, arg2);                                                                                      \
    func<ESM::BirthSign>(arg1, arg2);                                                                                  \
    func<ESM::BodyPart>(arg1, arg2);                                                                                   \
    func<ESM::Book>(arg1, arg2);                                                                                       \
    func<ESM::Class>(arg1, arg2);                                                                                      \
    func<ESM::Clothing>(arg1, arg2);                                                                                   \
    func<ESM::Container>(arg1, arg2);                                                                                  \
    func<ESM::Creature>(arg1, arg2);                                                                                   \
    func<ESM::CreatureLevList>(arg1, arg2);                                                                            \
    func<ESM::Dialogue>(arg1, arg2);                                                                                   \
    func<ESM::Door>(arg1, arg2);                                                                                       \
    func<ESM::Enchantment>(arg1, arg2);                                                                                \
    func<ESM::Faction>(arg1, arg2);                                                                                    \
    func<ESM::GameSetting>(arg1, arg2);                                                                                \
    func<ESM::Global>(arg1, arg2);                                                                                     \
    func<ESM::Ingredient>(arg1, arg2);                                                                                 \
    func<ESM::ItemLevList>(arg1, arg2);                                                                                \
    func<ESM::Light>(arg1, arg2);                                                                                      \
    func<ESM::Lockpick>(arg1, arg2);                                                                                   \
    func<ESM::Miscellaneous>(arg1, arg2);                                                                              \
    func<ESM::NPC>(arg1, arg2);                                                                                        \
    func<ESM::Potion>(arg1, arg2);                                                                                     \
    func<ESM::Probe>(arg1, arg2);                                                                                      \
    func<ESM::Race>(arg1, arg2);                                                                                       \
    func<ESM::Region>(arg1, arg2);                                                                                     \
    func<ESM::Repair>(arg1, arg2);                                                                                     \
    func<ESM::Script>(arg1, arg2);                                                                                     \
    func<ESM::Sound>(arg1, arg2);                                                                                      \
    func<ESM::SoundGenerator>(arg1, arg2);                                                                             \
    func<ESM::Spell>(arg1, arg2);                                                                                      \
    func<ESM::StartScript>(arg1, arg2);                                                                                \
    func<ESM::Weapon>(arg1, arg2);

template <typename T>
void printRecords(MWWorld::ESMStore& esmStore, std::ostream& outStream)
{
    const MWWorld::Store<T>& store = esmStore.get<T>();
    outStream << store.getSize() << " " << T::getRecordType() << " records" << std::endl;

    for (typename MWWorld::Store<T>::iterator it = store.begin(); it != store.end(); ++it)
    {
        const T& record = *it;
        outStream << record.mId << std::endl;
    }

    outStream << std::endl;
}

/// Print some basic diagnostics about the loaded content files, e.g. number of records and names of those records
/// Also used to test the iteration order of records
TEST_F(ContentFileTest, content_diagnostics_test)
{
    if (mContentFiles.empty())
    {
        std::cout << "No content files found, skipping test" << std::endl;
        return;
    }

    const auto file = TestingOpenMW::outputFilePath("test_content_diagnostics.txt");
    std::ofstream stream(file);

    RUN_TEST_FOR_TYPES(printRecords, mEsmStore, stream);

    std::cout << "diagnostics_test successful, results printed to " << Files::pathToUnicodeString(file) << std::endl;
}

// TODO:
/// Print results of autocalculated NPC spell lists. Also serves as test for attribute/skill autocalculation which the
/// spell autocalculation heavily relies on
/// - even incorrect rounding modes can completely change the resulting spell lists.
/*
TEST_F(ContentFileTest, autocalc_test)
{
    if (mContentFiles.empty())
    {
        std::cout << "No content files found, skipping test" << std::endl;
        return;
    }


}
*/

/// Base class for tests of ESMStore that do not rely on external content files
template <class T>
struct StoreTest : public ::testing::Test
{
};

TYPED_TEST_SUITE_P(StoreTest);

/// Create an ESM file in-memory containing the specified record.
/// @param deleted Write record with deleted flag?
template <typename T>
std::unique_ptr<std::istream> getEsmFile(T record, bool deleted, ESM::FormatVersion formatVersion)
{
    ESM::ESMWriter writer;
    auto stream = std::make_unique<std::stringstream>();
    writer.setFormatVersion(formatVersion);
    writer.save(*stream);
    writer.startRecord(T::sRecordId);
    record.save(writer, deleted);
    writer.endRecord(T::sRecordId);

    return stream;
}

namespace
{
    std::vector<ESM::FormatVersion> getFormats()
    {
        std::vector<ESM::FormatVersion> result({
            ESM::DefaultFormatVersion,
            ESM::CurrentContentFormatVersion,
            ESM::MaxOldFogOfWarFormatVersion,
            ESM::MaxUnoptimizedCharacterDataFormatVersion,
            ESM::MaxOldTimeLeftFormatVersion,
            ESM::MaxIntFallbackFormatVersion,
            ESM::MaxClearModifiersFormatVersion,
            ESM::MaxOldAiPackageFormatVersion,
            ESM::MaxOldSkillsAndAttributesFormatVersion,
            ESM::MaxOldCreatureStatsFormatVersion,
            ESM::MaxStringRefIdFormatVersion,
            ESM::MaxUseEsmCellIdFormatVersion,
        });
        for (ESM::FormatVersion v = result.back() + 1; v <= ESM::CurrentSaveGameFormatVersion; ++v)
            result.push_back(v);
        return result;
    }

    template <class T, class = std::void_t<>>
    struct HasBlankFunction : std::false_type
    {
    };

    template <class T>
    struct HasBlankFunction<T, std::void_t<decltype(std::declval<T>().blank())>> : std::true_type
    {
    };

    template <class T>
    constexpr bool hasBlankFunction = HasBlankFunction<T>::value;
}

/// Tests deletion of records.
TYPED_TEST_P(StoreTest, delete_test)
{
    using RecordType = TypeParam;

    for (const ESM::FormatVersion formatVersion : getFormats())
    {
        SCOPED_TRACE("FormatVersion: " + std::to_string(formatVersion));
        const ESM::RefId recordId = ESM::RefId::stringRefId("foobar");

        RecordType record;
        if constexpr (hasBlankFunction<RecordType>)
            record.blank();
        record.mId = recordId;

        ESM::ESMReader reader;
        ESM::Dialogue* dialogue = nullptr;

        {
            MWWorld::ESMStore esmStore;
            reader.open(getEsmFile(record, false, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue); // master file inserts a record
            esmStore.setUp();

            EXPECT_EQ(esmStore.get<RecordType>().getSize(), 1);
        }
        {
            MWWorld::ESMStore esmStore;
            reader.open(getEsmFile(record, false, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue); // master file inserts a record
            reader.open(getEsmFile(record, true, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue); // now a plugin deletes it
            esmStore.setUp();

            EXPECT_EQ(esmStore.get<RecordType>().getSize(), 0);
        }
        {
            MWWorld::ESMStore esmStore;
            reader.open(getEsmFile(record, false, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue); // master file inserts a record
            reader.open(getEsmFile(record, true, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue); // now a plugin deletes it
            // now another plugin inserts it again
            // expected behaviour is the record to reappear rather than staying deleted
            reader.open(getEsmFile(record, false, formatVersion), "filename");
            esmStore.load(reader, &dummyListener, dialogue);
            esmStore.setUp();

            EXPECT_EQ(esmStore.get<RecordType>().getSize(), 1);
        }
    }
}

template <typename T>
static unsigned int hasSameRecordId(const MWWorld::Store<T>& store, ESM::RecNameInts recName)
{
    if constexpr (MWWorld::HasRecordId<T>)
    {
        return T::sRecordId == recName ? 1 : 0;
    }
    else
    {
        return 0;
    }
}

template <typename T>
static void testRecNameIntCount(const MWWorld::Store<T>& store, const MWWorld::ESMStore::StoreTuple& stores)
{
    if constexpr (MWWorld::HasRecordId<T>)
    {
        const unsigned int recordIdCount
            = std::apply([](auto&&... x) { return (hasSameRecordId(x, T::sRecordId) + ...); }, stores);
        ASSERT_EQ(recordIdCount, static_cast<unsigned int>(1))
            << "The same RecNameInt is used twice ESM::REC_" << ESM::getRecNameString(T::sRecordId).toStringView();
    }
}

static void testAllRecNameIntUnique(const MWWorld::ESMStore::StoreTuple& stores)
{
    std::apply([&stores](auto&&... x) { (testRecNameIntCount(x, stores), ...); }, stores);
}

TEST(StoreTest, eachRecordTypeShouldHaveUniqueRecordId)
{
    testAllRecNameIntUnique(MWWorld::ESMStore::StoreTuple());
}

/// Tests overwriting of records.
TYPED_TEST_P(StoreTest, overwrite_test)
{
    using RecordType = TypeParam;

    for (const ESM::FormatVersion formatVersion : getFormats())
    {
        SCOPED_TRACE("FormatVersion: " + std::to_string(formatVersion));

        const ESM::RefId recordId = ESM::RefId::stringRefId("foobar");
        const ESM::RefId recordIdUpper = ESM::RefId::stringRefId("Foobar");

        RecordType record;
        if constexpr (hasBlankFunction<RecordType>)
            record.blank();
        record.mId = recordId;

        ESM::ESMReader reader;
        ESM::Dialogue* dialogue = nullptr;
        MWWorld::ESMStore esmStore;

        // master file inserts a record
        reader.open(getEsmFile(record, false, formatVersion), "filename");
        esmStore.load(reader, &dummyListener, dialogue);

        // now a plugin overwrites it with changed data
        record.mId = recordIdUpper; // change id to uppercase, to test case smashing while we're at it
        record.mModel = "the_new_model";
        reader.open(getEsmFile(record, false, formatVersion), "filename");
        esmStore.load(reader, &dummyListener, dialogue);

        esmStore.setUp();

        // verify that changes were actually applied
        const RecordType* overwrittenRec = esmStore.get<RecordType>().search(recordId);

        ASSERT_NE(overwrittenRec, nullptr);

        if constexpr (std::is_same_v<decltype(overwrittenRec->mModel), ESM::Path>)
            EXPECT_EQ(overwrittenRec->mModel.getOriginal(), "the_new_model");
        else
            EXPECT_EQ(overwrittenRec->mModel, "the_new_model");
    }
}

namespace
{
    using namespace ::testing;

    template <class T>
    struct StoreSaveLoadTest : public Test
    {
    };

    TYPED_TEST_SUITE_P(StoreSaveLoadTest);

    TYPED_TEST_P(StoreSaveLoadTest, shouldNotChangeRefId)
    {
        using RecordType = TypeParam;

        const int index = 3;
        const std::string stringId = "foobar";
        decltype(RecordType::mId) refId;
        if constexpr (ESM::HasIndex<RecordType> && !std::is_same_v<RecordType, ESM::LandTexture>)
            refId = RecordType::indexToRefId(index);
        else if constexpr (std::is_same_v<RecordType, ESM::Cell>)
        {
            refId = ESM::RefId::esm3ExteriorCell(0, 0);
        }
        else if constexpr (std::is_same_v<RecordType, ESM::Attribute>)
            refId = ESM::Attribute::Strength;
        else if constexpr (std::is_same_v<RecordType, ESM::Skill>)
            refId = ESM::Skill::Block;
        else if constexpr (std::is_same_v<RecordType, ESM::MagicEffect>)
            refId = ESM::MagicEffect::WaterBreathing;
        else
            refId = ESM::StringRefId(stringId);

        for (const ESM::FormatVersion formatVersion : getFormats())
        {
            SCOPED_TRACE("FormatVersion: " + std::to_string(formatVersion));

            RecordType record;

            if constexpr (hasBlankFunction<RecordType>)
                record.blank();

            record.mId = refId;

            if constexpr (ESM::HasStringId<RecordType>)
                record.mStringId = stringId;

            if constexpr (ESM::HasIndex<RecordType>)
                record.mIndex = index;

            if constexpr (std::is_same_v<RecordType, ESM::Global>)
                record.mValue = ESM::Variant(42);

            ESM::ESMReader reader;
            ESM::Dialogue* dialogue = nullptr;
            MWWorld::ESMStore esmStore;

            if constexpr (std::is_same_v<RecordType, ESM::Attribute>)
            {
                ASSERT_ANY_THROW(getEsmFile(record, false, formatVersion));
                continue;
            }

            reader.open(getEsmFile(record, false, formatVersion), "filename");
            ASSERT_NO_THROW(esmStore.load(reader, &dummyListener, dialogue));
            esmStore.setUp();

            const RecordType* result = nullptr;
            if constexpr (std::is_same_v<RecordType, ESM::LandTexture>)
            {
                const ESM::Path* const texture = esmStore.get<RecordType>().search(index, 0);
                ASSERT_NE(texture, nullptr);
                return;
            }
            else if constexpr (ESM::HasIndex<RecordType>)
                result = esmStore.get<RecordType>().search(index);
            else
                result = esmStore.get<RecordType>().search(refId);

            ASSERT_NE(result, nullptr);
            EXPECT_EQ(result->mId, refId);
        }
    }

    static_assert(ESM::HasStringId<ESM::Dialogue>);

    template <class T>
    concept CanSave = requires(T& record, ESM::ESMWriter& writer)
    {
        record.save(writer, bool());
    };

    template <class T>
    struct HasSaveFunction : std::bool_constant<CanSave<T>>
    {
    };

    template <class T>
    struct HasId : std::bool_constant<ESM::HasId<T>>
    {
    };

    template <class T>
    struct HasModel : std::bool_constant<ESM::HasModel<T>>
    {
    };

    template <class Head, class List>
    struct ConcatTypes;

    template <class Head, class... Ts>
    struct ConcatTypes<Head, std::tuple<Ts...>>
    {
        using Type = std::tuple<Head, Ts...>;
    };

    template <template <class...> class Predicate, class Out, class... Ins>
    struct FilterTypesImpl;

    template <template <class...> class Predicate, class Out, class Head, class... Tail>
    struct FilterTypesImpl<Predicate, Out, Head, Tail...>
    {
        using Type = typename FilterTypesImpl<Predicate,
            std::conditional_t<Predicate<Head>::value, typename ConcatTypes<Head, Out>::Type, Out>, Tail...>::Type;
    };

    template <template <class...> class Predicate, class Out>
    struct FilterTypesImpl<Predicate, Out>
    {
        using Type = Out;
    };

    template <template <class...> class Predicate, class List>
    struct FilterTypes;

    template <template <class...> class Predicate, class... Ts>
    struct FilterTypes<Predicate, std::tuple<Ts...>>
    {
        using Type = typename FilterTypesImpl<Predicate, std::tuple<>, Ts...>::Type;
    };

    template <class... T>
    struct ToRecordTypes;

    template <class... T>
    struct ToRecordTypes<std::tuple<MWWorld::Store<T>...>>
    {
        using Type = std::tuple<T...>;
    };

    template <class... T>
    struct AsTestingTypes;

    template <class... T>
    struct AsTestingTypes<std::tuple<T...>>
    {
        using Type = Types<T...>;
    };

    using RecordTypes = typename ToRecordTypes<MWWorld::ESMStore::StoreTuple>::Type;
    using RecordTypesWithId = typename FilterTypes<HasId, RecordTypes>::Type;
    using RecordTypesWithSave = typename FilterTypes<HasSaveFunction, RecordTypesWithId>::Type;
    using RecordTypesWithModel = typename FilterTypes<HasModel, RecordTypesWithSave>::Type;

    REGISTER_TYPED_TEST_SUITE_P(StoreSaveLoadTest, shouldNotChangeRefId);

    static_assert(std::tuple_size_v<RecordTypesWithSave> == 40);

    INSTANTIATE_TYPED_TEST_SUITE_P(
        RecordTypesTest, StoreSaveLoadTest, typename AsTestingTypes<RecordTypesWithSave>::Type);
}

REGISTER_TYPED_TEST_SUITE_P(StoreTest, overwrite_test, delete_test);

static_assert(std::tuple_size_v<RecordTypesWithModel> == 19);

INSTANTIATE_TYPED_TEST_SUITE_P(RecordTypesTest, StoreTest, typename AsTestingTypes<RecordTypesWithModel>::Type);

namespace ESM
{
    inline std::ostream& operator<<(std::ostream& stream, const ESM::DialInfo& value)
    {
        return stream << "ESM::DialInfo{.mId = " << value.mId << "}";
    }
}

namespace
{
    using namespace ::testing;

    struct DialogueData
    {
        ESM::Dialogue mDialogue;
        std::vector<ESM::DialInfo> mInfos;
    };

    DialogueData generateDialogueWithInfos(std::size_t infoCount)
    {
        DialogueData result;

        result.mDialogue.blank();
        result.mDialogue.mId = ESM::RefId::stringRefId("dialogue");
        result.mDialogue.mStringId = "Dialogue";

        for (std::size_t i = 0; i < infoCount; ++i)
        {
            ESM::DialInfo& info = result.mInfos.emplace_back();
            info.blank();
            info.mId = ESM::RefId::stringRefId("info" + std::to_string(i));
        }

        if (infoCount >= 2)
        {
            result.mInfos[0].mNext = result.mInfos[1].mId;
            result.mInfos[infoCount - 1].mPrev = result.mInfos[infoCount - 2].mId;
        }

        for (std::size_t i = 1; i < infoCount - 1; ++i)
        {
            result.mInfos[i].mPrev = result.mInfos[i - 1].mId;
            result.mInfos[i].mNext = result.mInfos[i + 1].mId;
        }

        return result;
    }

    std::unique_ptr<std::stringstream> saveDialogueWithInfos(
        const ESM::Dialogue& dialogue, std::span<const ESM::DialInfo> infos, std::span<const std::size_t> deleted = {})
    {
        auto stream = std::make_unique<std::stringstream>();

        ESM::ESMWriter writer;
        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
        writer.save(*stream);

        writer.startRecord(ESM::REC_DIAL);
        dialogue.save(writer);
        writer.endRecord(ESM::REC_DIAL);

        for (std::size_t i = 0; i < infos.size(); ++i)
        {
            writer.startRecord(ESM::REC_INFO);
            infos[i].save(writer, std::find(deleted.begin(), deleted.end(), i) != deleted.end());
            writer.endRecord(ESM::REC_INFO);
        }

        return stream;
    }

    void loadEsmStore(int index, std::unique_ptr<std::istream>&& stream, MWWorld::ESMStore& esmStore)
    {
        ESM::ESMReader reader;
        ESM::Dialogue* dialogue = nullptr;

        reader.setIndex(index);
        reader.open(std::move(stream), "test");
        esmStore.load(reader, &dummyListener, dialogue);
    }

    MATCHER_P(HasIdEqualTo, v, "")
    {
        return v == arg.mId;
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfos)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);
        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info1"), HasIdEqualTo("info2")));
    }

    TEST(MWWorldStoreTest, shouldIgnoreNextWhenLoadingDialogueInfos)
    {
        DialogueData data = generateDialogueWithInfos(3);

        std::reverse(data.mInfos.begin(), data.mInfos.end());

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);
        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info2"), HasIdEqualTo("info1")));
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosInsertingNewRecordBasedOnPrev)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo newInfo;
        newInfo.blank();
        newInfo.mId = ESM::RefId::stringRefId("newInfo");
        newInfo.mPrev = data.mInfos[1].mId;
        newInfo.mNext = ESM::RefId::stringRefId("invalid");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ newInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo,
            ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info1"), HasIdEqualTo("newInfo"), HasIdEqualTo("info2")));
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosInsertingNewRecordToFrontBasedOnEmptyPrev)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo newInfo;
        newInfo.blank();
        newInfo.mId = ESM::RefId::stringRefId("newInfo");
        newInfo.mNext = ESM::RefId::stringRefId("invalid");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ newInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo,
            ElementsAre(HasIdEqualTo("newInfo"), HasIdEqualTo("info0"), HasIdEqualTo("info1"), HasIdEqualTo("info2")));
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosInsertingNewRecordToBackWhenPrevIsNotFound)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo newInfo;
        newInfo.blank();
        newInfo.mId = ESM::RefId::stringRefId("newInfo");
        newInfo.mPrev = ESM::RefId::stringRefId("invalid");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ newInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo,
            ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info1"), HasIdEqualTo("info2"), HasIdEqualTo("newInfo")));
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosUpdatingExistingRecord)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo updatedInfo = data.mInfos[1];
        updatedInfo.mActor = ESM::RefId::stringRefId("newActor");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ updatedInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        ASSERT_EQ(dialogue->mInfo.size(), 3);
        EXPECT_EQ(std::next(dialogue->mInfo.begin())->mActor, "newActor");
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosMovingForwardExistingRecordBasedOnPrev)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo updatedInfo = data.mInfos[0];
        updatedInfo.mPrev = data.mInfos[2].mId;
        updatedInfo.mActor = ESM::RefId::stringRefId("newActor");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ updatedInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info1"), HasIdEqualTo("info2"), HasIdEqualTo("info0")));
        EXPECT_EQ(std::prev(dialogue->mInfo.end())->mActor, "newActor");
    }

    TEST(MWWorldStoreTest, shouldLoadDialogueWithInfosMovingBackwardExistingRecordBasedOnPrev)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo updatedInfo = data.mInfos[2];
        updatedInfo.mPrev = data.mInfos[0].mId;
        updatedInfo.mActor = ESM::RefId::stringRefId("newActor");

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ updatedInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info2"), HasIdEqualTo("info1")));
        EXPECT_EQ(std::next(dialogue->mInfo.begin())->mActor, "newActor");
    }

    TEST(MWWorldStoreTest, shouldPreservePositionWhenPrevIsTheSame)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos), esmStore);

        ESM::DialInfo newInfo = data.mInfos[0];
        newInfo.mPrev = data.mInfos[2].mId;
        newInfo.mNext = {};

        loadEsmStore(1, saveDialogueWithInfos(data.mDialogue, std::array{ newInfo }), esmStore);

        newInfo = data.mInfos[1];
        newInfo.mResponse = "test";

        loadEsmStore(2, saveDialogueWithInfos(data.mDialogue, std::array{ newInfo }), esmStore);

        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info1"), HasIdEqualTo("info2"), HasIdEqualTo("info0")));
        EXPECT_EQ(dialogue->mInfo.begin()->mResponse, "test");
    }

    TEST(MWWorldStoreTest, setUpShouldRemoveDeletedDialogueInfos)
    {
        const DialogueData data = generateDialogueWithInfos(3);

        MWWorld::ESMStore esmStore;
        const std::array<std::size_t, 1> deleted = { 1 };
        loadEsmStore(0, saveDialogueWithInfos(data.mDialogue, data.mInfos, deleted), esmStore);
        esmStore.setUp();

        const ESM::Dialogue* dialogue = esmStore.get<ESM::Dialogue>().search(ESM::RefId::stringRefId("dialogue"));
        ASSERT_NE(dialogue, nullptr);
        EXPECT_THAT(dialogue->mInfo, ElementsAre(HasIdEqualTo("info0"), HasIdEqualTo("info2")));
    }
}

TEST(MWWorldStoreTest, tes4SkillsUseWinningStableKeysAcrossMasterReorderingAndDeletion)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm", 0}, {"other.esm", 1}, {"patch.esp", 2}};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, std::uint32_t skill, std::uint32_t attribute, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("INDX"), bytes(skill))
            + sub(ESM::fourCC("DATA"), bytes(skill) + bytes(attribute) + bytes(std::uint32_t{0}) + bytes(1.f) + bytes(2.f));
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_SKIL, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload),
            std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 12, 0, false);
    load("other.esm", {}, 0x800, 13, 1, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Skill>(base), nullptr);
    ASSERT_NE(store.search<ESM4::Skill>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::Skill>(base)->mData->mActorValue, 12);
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 12, 5, false);
    EXPECT_EQ(store.search<ESM4::Skill>(base)->mData->mGoverningAttribute, 5);
    EXPECT_EQ(store.search<ESM4::Skill>(other)->mData->mActorValue, 13);
    EXPECT_EQ(store.search<ESM4::Skill>(other)->mData->mGoverningAttribute, 1);
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 12, 0, true);
    EXPECT_EQ(store.search<ESM4::Skill>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Skill>(other), nullptr);
}

TEST(MWWorldStoreTest, tes4SpellsUseWinningKeysAndRemapOnlyScriptReferencesAcrossReorderedMasters)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm",0},{"other.esm",1},{"patch.esp",2}};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, std::uint32_t script, std::uint32_t magnitude, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8,'\0'));
        const auto code = ESM::fourCC("SEFF");
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("SPIT"), bytes(std::uint32_t{4}) + std::string(12,'\0'))
            + sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(magnitude) + std::string(16,'\0'))
            + sub(ESM::fourCC("SCIT"), bytes(script) + bytes(std::uint32_t{3}) + bytes(ESM::fourCC("FIDG")));
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4,0,1,header)
            + record(ESM4::REC_SPEL,form,deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u,payload),
            std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream),name,nullptr,nullptr,true);
        reader.setModIndex(indices.at(name)); reader.updateModIndices(indices);
        store.loadESM4(reader,&dummyListener);
    };
    load("base.esm",{},0x800,0x810,50,false);
    load("other.esm",{},0x800,0x811,60,false);
    const auto base=ESM::FormKey::content("base.esm",0x800);
    const auto other=ESM::FormKey::content("other.esm",0x800);
    ASSERT_NE(store.search<ESM4::Spell>(base),nullptr);
    ASSERT_NE(store.search<ESM4::Spell>(other),nullptr);
    EXPECT_EQ(store.search<ESM4::Spell>(base)->mEffects[0].mMagnitude,50);
    load("patch.esp",{"other.esm","base.esm"},0x01000800,0x00000811,100,false);
    const auto* spell=store.search<ESM4::Spell>(base);
    ASSERT_NE(spell,nullptr); ASSERT_EQ(spell->mEffects.size(),1);
    const auto& effect=spell->mEffects[0];
    EXPECT_EQ(spell->mFormKey,base); EXPECT_EQ(effect.mId,ESM::fourCC("SEFF"));
    EXPECT_EQ(effect.mMagnitude,100); ASSERT_TRUE(effect.mScriptEffect);
    EXPECT_EQ(effect.mScriptEffect->mScript,ESM::FormKey::content("other.esm",0x811));
    EXPECT_EQ(effect.mScriptEffect->mVisualEffect,ESM::fourCC("FIDG"));
    EXPECT_EQ(store.search<ESM4::Spell>(other)->mEffects[0].mMagnitude,60);
    load("patch.esp",{"other.esm","base.esm"},0x01000800,0,0,true);
    EXPECT_EQ(store.search<ESM4::Spell>(base),nullptr);
    EXPECT_NE(store.search<ESM4::Spell>(other),nullptr);
}

TEST(MWWorldStoreTest, tes4EnchantmentsUseWinningKeysAndRemapOnlyScriptReferencesAcrossReorderedMasters)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm",0},{"other.esm",1},{"patch.esp",2}};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, std::uint32_t script, std::uint32_t magnitude, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8,'\0'));
        const auto code = ESM::fourCC("SEFF");
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("ENIT"), bytes(std::uint32_t{2}) + bytes(std::uint32_t{500}) + bytes(magnitude) + std::string(4,'\0'))
            + sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(magnitude) + std::string(16,'\0'))
            + sub(ESM::fourCC("SCIT"), bytes(script) + bytes(std::uint32_t{3}) + bytes(ESM::fourCC("FIDG")));
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4,0,1,header)
            + record(ESM4::REC_ENCH,form,deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u,payload),
            std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream),name,nullptr,nullptr,true);
        reader.setModIndex(indices.at(name)); reader.updateModIndices(indices);
        store.loadESM4(reader,&dummyListener);
    };
    load("base.esm",{},0x800,0x810,50,false);
    load("other.esm",{},0x800,0x811,60,false);
    const auto base=ESM::FormKey::content("base.esm",0x800);
    const auto other=ESM::FormKey::content("other.esm",0x800);
    ASSERT_NE(store.search<ESM4::Enchantment>(base),nullptr);
    ASSERT_NE(store.search<ESM4::Enchantment>(other),nullptr);
    EXPECT_EQ(store.search<ESM4::Enchantment>(base)->mEffects[0].mMagnitude,50);
    load("patch.esp",{"other.esm","base.esm"},0x01000800,0x00000811,100,false);
    const auto* spell=store.search<ESM4::Enchantment>(base);
    ASSERT_NE(spell,nullptr); ASSERT_EQ(spell->mEffects.size(),1);
    ASSERT_TRUE(spell->mData); EXPECT_EQ(spell->mData->mType,2);
    EXPECT_EQ(spell->mData->mCharge,500); EXPECT_EQ(spell->mData->mCost,100);
    const auto& effect=spell->mEffects[0];
    EXPECT_EQ(spell->mFormKey,base); EXPECT_EQ(effect.mId,ESM::fourCC("SEFF"));
    EXPECT_EQ(effect.mMagnitude,100); ASSERT_TRUE(effect.mScriptEffect);
    EXPECT_EQ(effect.mScriptEffect->mScript,ESM::FormKey::content("other.esm",0x811));
    EXPECT_EQ(effect.mScriptEffect->mVisualEffect,ESM::fourCC("FIDG"));
    EXPECT_EQ(store.search<ESM4::Enchantment>(other)->mEffects[0].mMagnitude,60);
    load("patch.esp",{"other.esm","base.esm"},0x01000800,0,0,true);
    EXPECT_EQ(store.search<ESM4::Enchantment>(base),nullptr);
    EXPECT_NE(store.search<ESM4::Enchantment>(other),nullptr);
}

TEST(MWWorldStoreTest, preparedPlayerRecordPublishesNoMetadataUntilCommitAndPreservesStaticInput)
{
    MWWorld::ESMStore store;
    ESM::NPC original{}; original.blank(); original.mId = ESM::RefId::stringRefId("Player");
    original.mName = "Original"; original.mRace = ESM::RefId::stringRefId("old-race");
    const auto* authored = store.insertStatic(original);
    auto next = original; next.mName = "Prepared"; next.mRace = ESM::RefId::stringRefId("new-race");
    {
        auto dropped = store.preparePlayerRecord(next);
        EXPECT_EQ(dropped.player().mName, "Prepared");
        EXPECT_EQ(dropped.customClass(), nullptr);
        EXPECT_EQ(store.get<ESM::NPC>().find(original.mId), authored);
        EXPECT_EQ(store.get<ESM::NPC>().getDynamicSize(), 0);
        EXPECT_EQ(store.get<ESM::NPC>().getSize(), 1);
        EXPECT_THROW(store.preparePlayerRecord(next), std::logic_error);
    }
    EXPECT_EQ(store.get<ESM::NPC>().find(original.mId), authored);
    auto prepared = store.preparePlayerRecord(next);
    const auto* committed = prepared.commit();
    ASSERT_NE(committed, nullptr);
    EXPECT_NE(committed, authored);
    EXPECT_EQ(committed, store.get<ESM::NPC>().find(original.mId));
    EXPECT_EQ(committed->mName, "Prepared");
    EXPECT_EQ(committed->mRace, next.mRace);
    EXPECT_EQ(authored->mName, "Original");
    EXPECT_EQ(authored->mRace, original.mRace);
    EXPECT_EQ(store.get<ESM::NPC>().getDynamicSize(), 1);
    EXPECT_EQ(store.get<ESM::NPC>().getSize(), 2);
    EXPECT_EQ(prepared.commit(), committed);
    EXPECT_EQ(&prepared.player(), committed);
    next.mName = "Replaced";
    auto replacement = store.preparePlayerRecord(next);
    EXPECT_EQ(committed->mName, "Prepared");
    EXPECT_EQ(replacement.commit(), committed); // Existing dynamic address remains stable.
    EXPECT_EQ(committed->mName, "Replaced");
    EXPECT_EQ(store.get<ESM::NPC>().getSize(), 2);
    EXPECT_EQ(store.find(original.mId), ESM::REC_NPC_);
}

TEST(MWWorldStoreTest, preparedPlayerCustomClassOwnsNodesAndConsumesItsIdOnlyOnceAtCommit)
{
    MWWorld::ESMStore store;
    ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player");
    store.insertStatic(player);
    ESM::Class custom{}; custom.blank(); custom.mName = "Prepared class";
    custom.mData.mAttribute = {ESM::Attribute::Strength, ESM::Attribute::Endurance};
    custom.mData.mSkills[0][1] = ESM::Skill::LongBlade;
    ESM::RefId planned;
    {
        auto dropped = store.preparePlayerRecord(player, &custom);
        ASSERT_NE(dropped.customClass(), nullptr);
        planned = dropped.player().mClass;
        EXPECT_EQ(planned, ESM::RefId::generated(0));
        EXPECT_EQ(dropped.customClass()->mId, planned);
        EXPECT_EQ(dropped.customClass()->mData.mSkills[0][1], ESM::Skill::LongBlade);
        EXPECT_EQ(store.find(planned), 0);
        EXPECT_EQ(store.get<ESM::Class>().getDynamicSize(), 0);
        EXPECT_EQ(store.get<ESM::NPC>().find(player.mId)->mClass, player.mClass);
    }
    auto source = store.preparePlayerRecord(player, &custom);
    EXPECT_EQ(source.player().mClass, planned);
    auto moved = std::move(source);
    EXPECT_EQ(source.commit(), nullptr);
    EXPECT_EQ(source.customClass(), nullptr);
    EXPECT_THROW(source.player(), std::logic_error);
    const auto* readyClass = moved.customClass();
    const auto* readyPlayer = moved.commit();
    EXPECT_EQ(store.get<ESM::Class>().find(planned), readyClass);
    EXPECT_EQ(readyClass->mName, custom.mName);
    EXPECT_EQ(readyPlayer->mClass, planned);
    EXPECT_EQ(store.find(planned), ESM::REC_CLAS);
    EXPECT_EQ(store.get<ESM::Class>().getDynamicSize(), 1);
    EXPECT_EQ(store.get<ESM::Class>().getSize(), 1);
    EXPECT_EQ(moved.commit(), readyPlayer);
    // Keeping a committed handle alive must not release a later preparation.
    auto second = store.preparePlayerRecord(*readyPlayer, &custom);
    EXPECT_EQ(second.player().mClass, ESM::RefId::generated(1));
    EXPECT_EQ(moved.commit(), readyPlayer);
    EXPECT_THROW(store.preparePlayerRecord(*readyPlayer), std::logic_error);
    const auto* replaced = second.commit();
    EXPECT_EQ(replaced, readyPlayer);
    EXPECT_EQ(replaced->mClass, ESM::RefId::generated(1));
    EXPECT_EQ(store.get<ESM::Class>().getDynamicSize(), 2);

    auto stream = std::make_unique<std::stringstream>();
    ESM::ESMWriter writer;
    writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
    writer.save(*stream);
    store.write(writer, dummyListener);
    ESM::ESMReader reader;
    reader.open(std::move(stream), "prepared-player-records");
    MWWorld::ESMStore restored;
    restored.insertStatic(player);
    while (reader.hasMoreRecs())
    {
        const auto type = reader.getRecName();
        reader.getRecHeader();
        ASSERT_TRUE(restored.readRecord(reader, type.toInt()));
    }
    restored.rebuildIdsIndex();
    EXPECT_EQ(restored.get<ESM::NPC>().find(player.mId)->mClass, replaced->mClass);
    for (unsigned i = 0; i < 2; ++i)
    {
        const auto id = ESM::RefId::generated(i);
        const auto* restoredClass = restored.get<ESM::Class>().find(id);
        EXPECT_EQ(restoredClass->mName, custom.mName);
        EXPECT_EQ(restoredClass->mData.mAttribute, custom.mData.mAttribute);
        EXPECT_EQ(restoredClass->mData.mSkills[0][1], ESM::Skill::LongBlade);
        EXPECT_EQ(restoredClass->mId, id);
    }
    {
        auto next = restored.preparePlayerRecord(*restored.get<ESM::NPC>().find(player.mId), &custom);
        EXPECT_EQ(next.player().mClass, ESM::RefId::generated(2));
        EXPECT_EQ(restored.get<ESM::Class>().getDynamicSize(), 2);
    }
    EXPECT_EQ(restored.generateId(), ESM::RefId::generated(2));
    EXPECT_EQ(store.generateId(), ESM::RefId::generated(2));
}

TEST(MWWorldStoreTest, preparedPlayerRecordRejectsInvalidIdentityMissingDefinitionAndGeneratedCollision)
{
    MWWorld::ESMStore store;
    ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player");
    EXPECT_THROW(store.preparePlayerRecord(player), std::invalid_argument);
    store.insertStatic(player);
    auto wrong = player; wrong.mId = ESM::RefId::stringRefId("Other");
    EXPECT_THROW(store.preparePlayerRecord(wrong), std::invalid_argument);
    ESM::Class custom{}; custom.blank();
    ESM::Miscellaneous collision{}; collision.blank(); collision.mId = ESM::RefId::generated(0);
    store.insertStatic(collision);
    EXPECT_THROW(store.preparePlayerRecord(player, &custom), std::invalid_argument);
    EXPECT_EQ(store.get<ESM::Class>().getDynamicSize(), 0);
    EXPECT_EQ(store.get<ESM::NPC>().getDynamicSize(), 0);
    EXPECT_EQ(store.find(collision.mId), ESM::REC_MISC);
    // The rejected preparation did not consume ID0 or leave its guard held.
    auto ordinary = store.preparePlayerRecord(player);
    EXPECT_NE(ordinary.commit(), nullptr);
    EXPECT_EQ(store.generateId(), ESM::RefId::generated(0));
}

TEST(MWWorldStoreTest, tes4CellOwnershipRankUsesWinningOverridesAndMasterRemapping)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm", 0}, {"other.esm", 1}, {"patch.esp", 2}};
    const std::vector<std::string> patchMasters{"other.esm", "base.esm"};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t id, std::optional<std::int32_t> rank, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0')
                + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        std::string payload;
        if (!deleted)
        {
            payload = sub(ESM::fourCC("DATA"), std::string(1, '\1'))
                + sub(ESM::fourCC("EDID"), name + "_Cell" + '\0')
                + sub(ESM::fourCC("XOWN"), bytes(std::uint32_t{0x801}));
            if (rank) payload += sub(ESM::fourCC("XRNK"), bytes(*rank));
        }
        const auto cell = record(ESM4::REC_CELL, id,
            deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload);
        const auto group = bytes(ESM4::REC_GRUP) + bytes(static_cast<std::uint32_t>(20 + cell.size()))
            + bytes(ESM4::REC_CELL) + bytes(std::int32_t{0}) + bytes(std::uint32_t{0}) + cell;
        auto stream = std::make_unique<std::stringstream>(
            record(ESM4::REC_TES4, 0, 1, header) + group, std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name)); reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 0, false);
    load("other.esm", {}, 0x800, 8, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Cell>(base), nullptr);
    ASSERT_NE(store.search<ESM4::Cell>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::Cell>(base)->mOwnershipRank, 0);
    EXPECT_EQ(store.search<ESM4::Cell>(other)->mOwnershipRank, 8);
    load("patch.esp", patchMasters, 0x01000800, 9, false);
    EXPECT_EQ(store.search<ESM4::Cell>(base)->mOwnershipRank, 9);
    EXPECT_EQ(store.search<ESM4::Cell>(other)->mOwnershipRank, 8);
    EXPECT_EQ(store.search<ESM4::Cell>(base)->mOwner, (ESM::FormId{0x801, 1}));
    // Omitted rank is a replacement, not a merge with the prior requirement.
    load("patch.esp", patchMasters, 0x01000800, std::nullopt, false);
    EXPECT_FALSE(store.search<ESM4::Cell>(base)->mOwnershipRank);
    EXPECT_EQ(store.search<ESM4::Cell>(other)->mOwnershipRank, 8);
    load("patch.esp", patchMasters, 0x01000800, std::nullopt, true);
    EXPECT_EQ(store.search<ESM4::Cell>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Cell>(other), nullptr);
}

namespace
{
    void populateSharedDefinitionContent(MWWorld::ESMStore& store)
    {
        ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player");
        player.mName = "Static Player";
        store.insertStatic(player);
        ESM::NPC actor = player; actor.mId = ESM::RefId::stringRefId("AllowedNpc");
        store.insertStatic(actor);
        ESM::Weapon weapon{}; weapon.blank(); weapon.mId = ESM::RefId(ESM::FormId{0x940, 0});
        weapon.mData.mHealth = 100;
        store.insertStatic(weapon);
        ESM4::Weapon native{}; native.mId = {0x940, 0}; native.mData.health = 100;
        store.getWritable<ESM4::Weapon>().insertStatic(native, ESM::FormKey::content("headless.esm", 0x940));
        ESM::Light light{}; light.blank(); light.mId = ESM::RefId::stringRefId("SharedLight");
        store.insertStatic(light);
    }

    std::unique_ptr<MWWorld::ESMStore> incomingSharedDefinitions(bool counterFault = false, bool duplicate = false)
    {
        auto store = std::make_unique<MWWorld::ESMStore>();
        for (int count = 0; count != (counterFault ? 18 : 128); ++count) store->generateId();
        ESM::Class characterClass{}; characterClass.blank(); characterClass.mId = ESM::RefId::generated(42);
        characterClass.mName = "Incoming class";
        store->getWritable<ESM::Class>().insert(characterClass);
        ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player");
        player.mName = "Incoming Player"; player.mClass = characterClass.mId;
        store->getWritable<ESM::NPC>().insert(player);
        ESM::NPC actor = player; actor.mId = ESM::RefId::stringRefId("AllowedNpc");
        actor.mName = "Incoming override";
        store->getWritable<ESM::NPC>().insert(actor);
        actor.mId = ESM::RefId::stringRefId("UnknownNpc");
        store->getWritable<ESM::NPC>().insert(actor);
        actor.mId = ESM::RefId::generated(45);
        store->getWritable<ESM::NPC>().insert(actor);
        ESM::Weapon weapon{}; weapon.blank(); weapon.mId = ESM::RefId(ESM::FormId{0x940, 0});
        weapon.mData.mHealth = 777;
        store->getWritable<ESM::Weapon>().insert(weapon);
        weapon.mId = ESM::RefId::generated(duplicate ? 42 : 44); weapon.mData.mHealth = 333;
        store->getWritable<ESM::Weapon>().insert(weapon);
        ESM::Light light{}; light.blank(); light.mId = ESM::RefId::stringRefId("SharedLight");
        light.mData.mTime = 17;
        store->getWritable<ESM::Light>().insert(light);
        return store;
    }

    std::string writeSharedDefinitions(const MWWorld::ESMStore& store)
    {
        std::ostringstream bytes;
        ESM::ESMWriter writer;
        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
        writer.save(bytes);
        Loading::Listener progress;
        store.write(writer, progress);
        return bytes.str();
    }
}

namespace
{
    auto canonicalSharedDefinitions(const MWWorld::ESMStore& store)
    {
        const auto bytes = writeSharedDefinitions(store);
        ESM::ESMReader reader;
        reader.open(std::make_unique<std::istringstream>(bytes), "canonical-shared-definition-records");
        std::vector<std::pair<std::uint32_t, std::string>> records;
        while (reader.hasMoreRecs())
        {
            const auto type = reader.getRecName(); reader.getRecHeader();
            records.emplace_back(type.toInt(), bytes.substr(reader.getFileOffset(), reader.getContext().leftRec));
            reader.skipRecord();
        }
        std::sort(records.begin(), records.end());
        return records;
    }
}

TEST(MWWorldStoreTest, PreparedSharedDefinitionsMatchOrdinaryRestoreAndRetainIncomingAddresses)
{
    MWWorld::ESMStore store, ordinary;
    populateSharedDefinitionContent(store);
    populateSharedDefinitionContent(ordinary);
    auto incoming = incomingSharedDefinitions();
    const auto input = writeSharedDefinitions(*incoming);
    const auto* weapon = incoming->get<ESM::Weapon>().find(ESM::RefId::generated(44));
    const auto* player = incoming->get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
    const auto* staticWeapon = store.get<ESM::Weapon>().searchStatic(ESM::RefId(ESM::FormId{0x940, 0}));
    auto plan = store.prepareDynamicRecords(std::move(incoming));
    EXPECT_FALSE(plan.isValid());
    EXPECT_EQ(plan.commit(), nullptr);
    EXPECT_EQ(store.get<ESM::Weapon>().getDynamicSize(), 0);
    store.clearDynamic();
    ordinary.clearDynamic();
    ESM::ESMReader reader;
    reader.open(std::make_unique<std::istringstream>(input), "ordinary-shared-definition-restore");
    while (reader.hasMoreRecs())
    {
        const auto type = reader.getRecName(); reader.getRecHeader();
        ASSERT_TRUE(ordinary.readRecord(reader, type.toInt()));
    }
    ordinary.rebuildIdsIndex();
    ASSERT_TRUE(plan.isValid());
    EXPECT_EQ(plan.commit(), player);
    EXPECT_FALSE(plan.isValid());
    EXPECT_EQ(plan.commit(), nullptr);
    EXPECT_EQ(store.get<ESM::Weapon>().find(ESM::RefId::generated(44)), weapon);
    EXPECT_EQ(store.get<ESM::Weapon>().searchStatic(staticWeapon->mId), staticWeapon);
    EXPECT_EQ(store.get<ESM::Weapon>().find(staticWeapon->mId)->mData.mHealth, 777);
    EXPECT_EQ(store.get<ESM::NPC>().find(player->mId)->mClass, ESM::RefId::generated(42));
    EXPECT_EQ(store.get<ESM::NPC>().search(ESM::RefId::stringRefId("UnknownNpc")), nullptr);
    EXPECT_NE(store.get<ESM::NPC>().search(ESM::RefId::generated(45)), nullptr);
    for (const auto id : {player->mId, staticWeapon->mId, ESM::RefId::generated(44), ESM::RefId::generated(45)})
        EXPECT_EQ(store.find(id), ordinary.find(id));
    EXPECT_EQ(canonicalSharedDefinitions(store), canonicalSharedDefinitions(ordinary));
    EXPECT_EQ(store.generateId(), ESM::RefId::generated(128));
    EXPECT_EQ(ordinary.generateId(), ESM::RefId::generated(128));
    EXPECT_EQ(store.generateId(), ordinary.generateId());
}

TEST(MWWorldStoreTest, PreparedSharedDefinitionsDiscardRejectStaleClearAndDestroyedStore)
{
    std::optional<MWWorld::ESMStore::PreparedDynamicRecords> orphan;
    {
        MWWorld::ESMStore store;
        populateSharedDefinitionContent(store);
        const auto before = writeSharedDefinitions(store);
        { auto discarded = store.prepareDynamicRecords(incomingSharedDefinitions()); }
        EXPECT_EQ(writeSharedDefinitions(store), before);
        auto stale = store.prepareDynamicRecords(incomingSharedDefinitions());
        store.clearDynamic(); store.clearDynamic();
        EXPECT_FALSE(stale.isValid());
        EXPECT_EQ(stale.commit(), nullptr);
        auto mutated = store.prepareDynamicRecords(incomingSharedDefinitions());
        store.clearDynamic();
        ESM::Weapon changed{}; changed.blank(); changed.mId = ESM::RefId::generated(3);
        store.getWritable<ESM::Weapon>().insert(changed);
        EXPECT_FALSE(mutated.isValid());
        EXPECT_EQ(mutated.commit(), nullptr);
        orphan.emplace(store.prepareDynamicRecords(incomingSharedDefinitions()));
    }
    EXPECT_FALSE(orphan->isValid());
    EXPECT_EQ(orphan->commit(), nullptr);
}

TEST(MWWorldStoreTest, PreparedSharedDefinitionsRejectIdentityReuseAndUseStaticPlayerFallback)
{
    MWWorld::ESMStore store;
    populateSharedDefinitionContent(store);
    EXPECT_THROW(store.prepareDynamicRecords(incomingSharedDefinitions(true)), std::invalid_argument);
    EXPECT_THROW(store.prepareDynamicRecords(incomingSharedDefinitions(false, true)), std::invalid_argument);
    auto incoming = std::make_unique<MWWorld::ESMStore>();
    auto plan = store.prepareDynamicRecords(std::move(incoming));
    store.clearDynamic();
    const auto* restored = plan.commit();
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->mName, "Static Player");
    EXPECT_EQ(store.get<ESM::NPC>().getDynamicSize(), 1);
    EXPECT_EQ(store.generateId(), ESM::RefId::generated(0));
}

TEST(MWWorldStoreTest, PreparedSharedDefinitionsInvalidateSiblingEvenWhenOnlyDefaultPlayerIsPublished)
{
    MWWorld::ESMStore store;
    populateSharedDefinitionContent(store);
    auto first = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    auto sibling = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    store.clearDynamic();
    ASSERT_TRUE(first.isValid());
    ASSERT_TRUE(sibling.isValid());
    const auto* player = first.commit();
    ASSERT_NE(player, nullptr);
    EXPECT_FALSE(sibling.isValid());
    EXPECT_EQ(sibling.commit(), nullptr);
    EXPECT_EQ(store.get<ESM::NPC>().find(player->mId), player);
    auto next = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    store.clearDynamic();
    EXPECT_TRUE(next.isValid());
    EXPECT_NE(next.commit(), nullptr);
}

TEST(MWWorldStoreTest, PreparedInventoryReferencesUseIncomingOrStaticDefinitionsAcrossClear)
{
    MWClass::Weapon::registerSelf();
    MWWorld::ESMStore store;
    populateSharedDefinitionContent(store);
    const auto id = ESM::RefId(ESM::FormId{0x940, 0});
    const auto* immutable = store.get<ESM::Weapon>().searchStatic(id);
    ESM::Weapon outgoing = *immutable;
    outgoing.mName = "Outgoing override";
    store.getWritable<ESM::Weapon>().insert(outgoing);
    MWWorld::ESMStore empty;
    MWWorld::ManualRef fallback(store, id, 3, &empty);
    EXPECT_EQ(fallback.getPtr().get<ESM::Weapon>()->mBase, immutable);
    auto incoming = incomingSharedDefinitions();
    const auto* accepted = incoming->get<ESM::Weapon>().find(id);
    auto definitions = store.prepareDynamicRecords(std::move(incoming));
    MWWorld::ManualRef replacement(store, id, 2, &definitions.definitions());
    EXPECT_EQ(replacement.getPtr().get<ESM::Weapon>()->mBase, accepted);
    store.clearDynamic();
    ASSERT_NE(definitions.commit(), nullptr);
    EXPECT_EQ(fallback.getPtr().get<ESM::Weapon>()->mBase->mData.mHealth, 100);
    EXPECT_EQ(replacement.getPtr().get<ESM::Weapon>()->mBase, store.get<ESM::Weapon>().find(id));
    EXPECT_EQ(replacement.getPtr().get<ESM::Weapon>()->mBase->mData.mHealth, 777);
    EXPECT_EQ(replacement.getPtr().getCellRef().getCount(false), 2);
    EXPECT_THROW(definitions.definitions(), std::logic_error);
}

TEST(MWWorldStoreTest, PreparedInventoryReferencesRejectOutgoingOnlyDefinitions)
{
    MWWorld::ESMStore store, empty;
    populateSharedDefinitionContent(store);
    ESM::Weapon outgoing{}; outgoing.blank(); outgoing.mId = store.generateId();
    store.getWritable<ESM::Weapon>().insert(outgoing);
    store.rebuildIdsIndex();
    EXPECT_THROW(MWWorld::ManualRef(store, outgoing.mId, 1, &empty), std::logic_error);
}

TEST(MWWorldStoreTest, RestoreLookupMatchesPreparedPublicationAcrossEverySavedDefinitionFamily)
{
    const auto check = []<class T>() {
        for (int mode = 0; mode != 4; ++mode)
        {
            SCOPED_TRACE(T::sRecordId);
            SCOPED_TRACE(mode);
            MWWorld::ESMStore store;
            populateSharedDefinitionContent(store);
            auto incoming = std::make_unique<MWWorld::ESMStore>();
            const auto id = mode == 1 ? incoming->generateId() : ESM::RefId::stringRefId("restore-lookup");
            T record{};
            record.blank();
            record.mId = id;
            const T* immutable = nullptr;
            if (mode >= 2)
                immutable = store.getWritable<T>().insertStatic(record);
            const T* saved = nullptr;
            if (mode != 3)
                saved = incoming->getWritable<T>().insert(record);
            // Populate an outgoing family independently of the incoming type.
            // Rebuilding that index must never supply restore's missing types.
            ESM::Weapon outgoing{}; outgoing.blank(); outgoing.mId = id;
            store.getWritable<ESM::Weapon>().insert(outgoing);
            store.rebuildIdsIndex();
            const bool accepted = mode != 3
                && (!MWWorld::ESMStore::isSavedDynamicRecordOverrideOnly(T::sRecordId)
                    || mode != 0);
            const auto* expected = accepted ? saved : immutable;
            const auto beforeDynamic = store.get<T>().getDynamicSize();
            const auto beforeIndex = store.find(id);
            const auto type = store.findForRestore(id, *incoming);
            EXPECT_EQ(store.searchForRestore<T>(id, *incoming), expected);
            EXPECT_EQ(store.get<T>().getDynamicSize(), beforeDynamic);
            EXPECT_EQ(store.find(id), beforeIndex);
            auto plan = store.prepareDynamicRecords(std::move(incoming));
            EXPECT_EQ(store.findForRestore(id, plan.definitions()), type);
            EXPECT_EQ(store.searchForRestore<T>(id, plan.definitions()), expected);
            store.clearDynamic();
            ASSERT_NE(plan.commit(), nullptr);
            EXPECT_EQ(store.find(id), type);
            EXPECT_EQ(store.get<T>().search(id), expected);
        }
    };
    check.template operator()<ESM::Potion>();
    check.template operator()<ESM::Armor>();
    check.template operator()<ESM::Book>();
    check.template operator()<ESM::Class>();
    check.template operator()<ESM::Clothing>();
    check.template operator()<ESM::Enchantment>();
    check.template operator()<ESM::Spell>();
    check.template operator()<ESM::Weapon>();
    check.template operator()<ESM::NPC>();
    check.template operator()<ESM::Creature>();
    check.template operator()<ESM::Container>();
    check.template operator()<ESM::Miscellaneous>();
    check.template operator()<ESM::Activator>();
    check.template operator()<ESM::ItemLevList>();
    check.template operator()<ESM::CreatureLevList>();
    check.template operator()<ESM::Light>();
    check.template operator()<ESM::Static>();
    check.template operator()<ESM::Door>();
    check.template operator()<ESM::Probe>();
    check.template operator()<ESM::Ingredient>();
}

TEST(MWWorldStoreTest, PreparedManualReferencesIgnoreOutgoingTypeAndAcceptIncomingTypeWithoutOutgoingIndex)
{
    MWClass::Armor::registerSelf();
    MWClass::Weapon::registerSelf();
    const auto id = ESM::RefId::stringRefId("restore-type");
    MWWorld::ESMStore store;
    populateSharedDefinitionContent(store);
    ESM::Armor immutable{}; immutable.blank(); immutable.mId = id;
    immutable.mName = "Immutable armor";
    const auto* base = store.getWritable<ESM::Armor>().insertStatic(immutable);
    ESM::Weapon outgoing{}; outgoing.blank(); outgoing.mId = id;
    outgoing.mName = "Outgoing weapon";
    store.getWritable<ESM::Weapon>().insert(outgoing);
    store.rebuildIdsIndex();
    ASSERT_EQ(store.find(id), ESM::REC_WEAP);
    MWWorld::ESMStore empty;
    MWWorld::ManualRef fallback(store, id, 2, &empty);
    ASSERT_EQ(fallback.getPtr().getType(), ESM::REC_ARMO);
    EXPECT_EQ(fallback.getPtr().get<ESM::Armor>()->mBase, base);
    MWWorld::ESMStore incoming;
    outgoing.mName = "Incoming weapon";
    const auto* saved = incoming.getWritable<ESM::Weapon>().insert(outgoing);
    EXPECT_EQ(incoming.find(id), 0); // Raw prepared inputs need no mutable ID cache.
    MWWorld::ManualRef replacement(store, id, 3, &incoming);
    ASSERT_EQ(replacement.getPtr().getType(), ESM::REC_WEAP);
    EXPECT_EQ(replacement.getPtr().get<ESM::Weapon>()->mBase, saved);
    EXPECT_EQ(replacement.getPtr().getCellRef().getCount(false), 3);
    // With no outgoing weapon, the incoming higher-precedence type still wins.
    store.clearDynamic();
    MWWorld::ManualRef afterClear(store, id, 3, &incoming);
    ASSERT_EQ(afterClear.getPtr().getType(), ESM::REC_WEAP);
    EXPECT_EQ(afterClear.getPtr().get<ESM::Weapon>()->mBase, saved);
}

TEST(MWWorldStoreTest, RestoreLookupIncludesLateFacadesAndDoesNotBorrowOutgoingNativeMiscProjections)
{
    MWClass::Armor::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    MWClass::Lockpick::registerSelf();
    MWClass::Repair::registerSelf();
    MWWorld::ESMStore store, incoming;
    populateSharedDefinitionContent(store);
    const auto lateId = ESM::RefId::stringRefId("late-facade");
    EXPECT_EQ(store.findStatic(lateId), 0);
    ESM::Armor armor{}; armor.blank(); armor.mId = lateId;
    const auto* facade = store.getWritable<ESM::Armor>().insertStatic(armor);
    EXPECT_EQ(store.findStatic(lateId), 0);
    MWWorld::ManualRef late(store, lateId, 1, &incoming);
    EXPECT_EQ(late.getPtr().get<ESM::Armor>()->mBase, facade);
    for (bool repair : {false, true})
    {
        SCOPED_TRACE(repair);
        const auto id = ESM::RefId(ESM::FormId{repair ? 0x961u : 0x960u, 0});
        ESM4::MiscItem native{}; native.mId = *id.getIf<ESM::FormId>();
        store.getWritable<ESM4::MiscItem>().insertStatic(native,
            ESM::FormKey::content("headless.esm", repair ? 0x961 : 0x960));
        ESM::Miscellaneous misc{}; misc.blank(); misc.mId = id;
        const auto* immutable = store.getWritable<ESM::Miscellaneous>().insertStatic(misc);
        ESM::Lockpick pick{}; pick.blank(); pick.mId = id;
        store.getWritable<ESM::Lockpick>().insert(pick);
        ESM::Repair tool{}; tool.blank(); tool.mId = id;
        if (repair) store.getWritable<ESM::Repair>().insert(tool);
        store.rebuildIdsIndex();
        MWWorld::ManualRef restored(store, id, 1, &incoming);
        EXPECT_EQ(restored.getPtr().get<ESM::Miscellaneous>()->mBase, immutable);
        // A real static projection retains native dispatch, unlike an outgoing
        // dynamic lookalike that disappears at the load clear boundary.
        if (repair)
        {
            const auto* projected = store.getWritable<ESM::Repair>().insertStatic(tool);
            MWWorld::ManualRef staticTool(store, id, 1, &incoming);
            EXPECT_EQ(staticTool.getPtr().get<ESM::Repair>()->mBase, projected);
        }
        else
        {
            const auto* projected = store.getWritable<ESM::Lockpick>().insertStatic(pick);
            MWWorld::ManualRef staticTool(store, id, 1, &incoming);
            EXPECT_EQ(staticTool.getPtr().get<ESM::Lockpick>()->mBase, projected);
        }
    }
}

TEST(MWWorldStoreRetentionTest, TypedRecordsKeepOriginalAddressesAndCounters)
{
    MWWorld::ESMStore store;
    ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player"); player.mName = "outgoing player";
    store.getWritable<ESM::NPC>().insertStatic(player); store.getWritable<ESM::NPC>().insert(player);
    ESM::Weapon item{}; item.blank(); item.mId = ESM::RefId(ESM::GeneratedRefId{200}); item.mName = "outgoing weapon";
    const auto* outgoing = store.getWritable<ESM::Weapon>().insert(item);
    const auto* outgoingPlayer = store.get<ESM::NPC>().search(player.mId);
    const auto oldCounter = store.generateId().getIf<ESM::GeneratedRefId>()->getValue() + 1;
    store.rebuildIdsIndex();
    auto runtime = store.retainRuntime();
    EXPECT_THROW(store.clearDynamic(), std::logic_error);
    EXPECT_THROW(store.generateId(), std::logic_error);
    EXPECT_THROW(store.retainRuntime(), std::logic_error);
    ASSERT_TRUE(runtime.detach());
    EXPECT_FALSE(store.get<ESM::Weapon>().search(item.mId));
    EXPECT_EQ(outgoing->mName, "outgoing weapon"); EXPECT_EQ(outgoingPlayer->mName, "outgoing player");
    item.mName = "candidate"; store.getWritable<ESM::Weapon>().insert(item);
    player.mName = "candidate player"; store.getWritable<ESM::NPC>().insert(player);
    store.rebuildIdsIndex(); store.generateId();
    ASSERT_TRUE(runtime.restore()); EXPECT_FALSE(runtime.restore());
    EXPECT_EQ(store.get<ESM::Weapon>().search(item.mId), outgoing);
    EXPECT_EQ(store.get<ESM::NPC>().search(player.mId), outgoingPlayer);
    EXPECT_EQ(store.find(item.mId), ESM::REC_WEAP);
    EXPECT_EQ(store.generateId().getIf<ESM::GeneratedRefId>()->getValue(), oldCounter);
}

TEST(MWWorldStoreRetentionTest, LegacyAndNativeCellIndexesReturnOriginalNodes)
{
    MWWorld::ESMStore store;
    ESM::Cell cell{}; cell.mData.mX = 10; cell.mData.mY = 20; cell.updateId(); cell.mName = "old exterior";
    auto* old = store.getWritable<ESM::Cell>().insert(cell);
    ESM4::Cell native{}; native.mId = ESM::RefId(ESM::FormId{0x800, 0}); native.mCellFlags = ESM4::CELL_Interior; native.mEditorId = "retained-room";
    store.getWritable<ESM4::Cell>().insertStatic(native);
    native.mFullName = "outgoing interior";
    auto* oldNative = store.getWritable<ESM4::Cell>().insert(native);
    auto runtime = store.retainRuntime(); ASSERT_TRUE(runtime.detach());
    EXPECT_FALSE(store.get<ESM::Cell>().search(cell.mId));
    EXPECT_NE(store.get<ESM4::Cell>().searchCellName("retained-room"), oldNative);
    cell.mName = "candidate exterior"; store.getWritable<ESM::Cell>().insert(cell);
    native.mFullName = "candidate interior"; store.getWritable<ESM4::Cell>().insert(native);
    ASSERT_TRUE(runtime.restore());
    EXPECT_EQ(store.get<ESM::Cell>().search(cell.mId), old);
    EXPECT_EQ(store.get<ESM::Cell>().search(10, 20), old);
    EXPECT_EQ(store.get<ESM4::Cell>().searchCellName("retained-room"), oldNative);
    EXPECT_EQ(old->mName, "old exterior"); EXPECT_EQ(oldNative->mFullName, "outgoing interior");
}

TEST(MWWorldStoreRetentionTest, CommitAndOwnerDestructionInvalidateHandles)
{
    auto store = std::make_unique<MWWorld::ESMStore>();
    ESM::Weapon item{}; item.blank(); item.mId = ESM::RefId(ESM::GeneratedRefId{201}); item.mName = "old";
    store->getWritable<ESM::Weapon>().insert(item);
    auto runtime = store->retainRuntime(); ASSERT_TRUE(runtime.detach());
    item.mName = "new"; auto* current = store->getWritable<ESM::Weapon>().insert(item);
    runtime.discard(); EXPECT_FALSE(runtime.restore()); EXPECT_EQ(store->get<ESM::Weapon>().search(item.mId), current);
    auto destroyed = store->retainRuntime(); ASSERT_TRUE(destroyed.detach()); store.reset();
    EXPECT_FALSE(destroyed.restore()); EXPECT_FALSE(destroyed.detach());
}

TEST(MWWorldStoreRetentionTest, RestoresRecordsAndSpellCacheAfterAdmittedDefinitionInstall)
{
    MWWorld::ESMStore store; ESM::NPC player{}; player.blank();
    player.mId = ESM::RefId::stringRefId("Player"); player.mName = "outgoing";
    store.insertStatic(player); store.getWritable<ESM::NPC>().insert(player); store.rebuildIdsIndex();
    const auto* oldPlayer = store.get<ESM::NPC>().search(player.mId);
    const auto oldSpells = store.getSpellList(player.mId).first;
    const auto oldNext = store.generateId().getIf<ESM::GeneratedRefId>()->getValue() + 1;
    auto runtime = store.retainRuntime();
    auto definitions = std::make_unique<MWWorld::ESMStore>();
    ESM::Weapon item{}; item.blank(); item.mId = ESM::RefId(ESM::GeneratedRefId{77});
    definitions->getWritable<ESM::Weapon>().insert(item);
    for (int i = 0; i < 78; ++i) definitions->generateId();
    auto prepared = store.prepareDynamicRecords(std::move(definitions));
    ASSERT_TRUE(runtime.detach()); store.clearDynamic(); ASSERT_TRUE(prepared.commit());
    const auto newSpells = store.getSpellList(player.mId).first;
    EXPECT_NE(oldSpells, newSpells); EXPECT_NE(store.get<ESM::NPC>().search(player.mId), oldPlayer);
    ASSERT_TRUE(runtime.restore());
    EXPECT_EQ(store.get<ESM::NPC>().search(player.mId), oldPlayer);
    EXPECT_EQ(store.getSpellList(player.mId).first, oldSpells);
    EXPECT_EQ(store.getSpellList(player.mId).first, oldSpells);
    EXPECT_FALSE(store.get<ESM::Weapon>().search(item.mId));
    EXPECT_EQ(store.generateId().getIf<ESM::GeneratedRefId>()->getValue(), oldNext);
    // Restored generations allow the next ordinary one-clear admission lifecycle.
    auto again = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    store.clearDynamic(); EXPECT_TRUE(again.commit());
}

TEST(MWWorldStoreRetentionTest, NativeFormKeysCellFilteringAndLandPositionsSurviveRollback)
{
    MWWorld::ESMStore store;
    ESM4::Cell cell{}; cell.mId = ESM::RefId(ESM::FormId{0x810, 0});
    cell.mX = 7; cell.mY = 9; cell.mParent = ESM::RefId(ESM::FormId{0x820, 0}); cell.mEditorId = "native-retained-cell";
    const auto* immutable = store.getWritable<ESM4::Cell>().insertStatic(cell);
    const auto location = cell.getExteriorCellLocation();
    ESM4::Cell persistent = cell; persistent.mId = ESM::RefId(ESM::FormId{0x811, 0});
    persistent.mX = 80; persistent.mEditorId = "persistent-cell"; persistent.mFlags = ESM4::Rec_Persistent;
    store.getWritable<ESM4::Cell>().insertStatic(persistent);
    const auto* oldCell = store.getWritable<ESM4::Cell>().insert(cell);
    ESM4::Land land{}; land.mId = {0x830, 0}; land.mCell = {0x810, 0};
    const auto* staticLand = store.getWritable<ESM4::Land>().insertStatic(land);
    const auto* oldLand = store.getWritable<ESM4::Land>().insert(land);
    store.getWritable<ESM4::Land>().updateLandPositions(store.get<ESM4::Cell>());
    ESM4::Weapon weapon{}; weapon.mId = {0x840, 0};
    const auto key = ESM::FormKey::dynamic("retained-weapon", 3);
    const auto* oldWeapon = store.getWritable<ESM4::Weapon>().insert(weapon, key);
    auto runtime = store.retainRuntime(); ASSERT_TRUE(runtime.detach());
    EXPECT_EQ(store.get<ESM4::Cell>().searchExterior(location), immutable);
    EXPECT_FALSE(store.get<ESM4::Cell>().searchExterior(persistent.getExteriorCellLocation()));
    EXPECT_EQ(store.get<ESM4::Land>().search(location), staticLand);
    EXPECT_FALSE(store.get<ESM4::Weapon>().search(key));
    cell.mX = 30; cell.mY = 31; store.getWritable<ESM4::Cell>().insert(cell);
    store.getWritable<ESM4::Land>().insert(land);
    store.getWritable<ESM4::Land>().updateLandPositions(store.get<ESM4::Cell>());
    store.getWritable<ESM4::Weapon>().insert(weapon, key);
    ASSERT_TRUE(runtime.restore());
    EXPECT_EQ(store.get<ESM4::Cell>().searchExterior(location), oldCell);
    EXPECT_EQ(store.get<ESM4::Land>().search(location), oldLand);
    EXPECT_FALSE(store.get<ESM4::Land>().search(cell.getExteriorCellLocation()));
    EXPECT_EQ(store.get<ESM4::Weapon>().search(key), oldWeapon);
    EXPECT_EQ(store.get<ESM4::Weapon>().findFormKey(ESM::RefId(weapon.mId)), key);
}

TEST(MWWorldStoreRetentionTest, RejectsSourceChangesAndRollsBackPreparationOnScopeExit)
{
    MWWorld::ESMStore store; ESM::Weapon item{}; item.blank();
    item.mId = ESM::RefId(ESM::GeneratedRefId{200});
    const auto* original = store.getWritable<ESM::Weapon>().insert(item);
    {
        auto runtime = store.retainRuntime(); auto moved = std::move(runtime);
        EXPECT_FALSE(runtime.detach()); EXPECT_EQ(store.get<ESM::Weapon>().search(item.mId), original);
    }
    {
        auto changed = store.retainRuntime();
        item.mId = ESM::RefId(ESM::GeneratedRefId{201}); store.getWritable<ESM::Weapon>().insert(item);
        EXPECT_FALSE(changed.detach()); EXPECT_TRUE(changed.restore());
        EXPECT_EQ(store.get<ESM::Weapon>().search(ESM::RefId(ESM::GeneratedRefId{200})), original);
        EXPECT_TRUE(store.get<ESM::Weapon>().search(item.mId));
    }
    EXPECT_NO_THROW(store.generateId());
}

TEST(MWWorldStoreRetentionTest, CoordinatesBaseAndCellRollbackWithoutRecreatingReferences)
{
    MWClass::Weapon::registerSelf(); MWWorld::ESMStore store;
    ESM::Weapon weapon{}; weapon.blank(); weapon.mId = ESM::RefId(ESM::GeneratedRefId{200}); weapon.mName = "old base";
    const auto* oldBase = store.getWritable<ESM::Weapon>().insert(weapon);
    ESM::ReadersCache readers; MWWorld::WorldModel model(store, readers);
    auto* oldCell = &model.getDraftCell();
    ESM::CellRef reference{}; reference.blank(); reference.mRefID = weapon.mId; reference.mRefNum = {101, -1};
    MWWorld::LiveCellRef<ESM::Weapon> original(reference, oldBase);
    MWWorld::Ptr old(oldCell->insert(&original), oldCell); model.registerPtr(old);
    auto cells = model.retainRuntime(); auto bases = store.retainRuntime();
    ASSERT_TRUE(cells.detach()); ASSERT_TRUE(bases.detach());
    weapon.mName = "candidate base"; const auto* newBase = store.getWritable<ESM::Weapon>().insert(weapon);
    auto* newCell = &model.getDraftCell(); MWWorld::LiveCellRef<ESM::Weapon> candidate(reference, newBase);
    MWWorld::Ptr incoming(newCell->insert(&candidate), newCell); model.registerPtr(incoming);
    EXPECT_EQ(old.get<ESM::Weapon>()->mBase, oldBase); EXPECT_EQ(oldBase->mName, "old base");
    EXPECT_EQ(model.getPtr(reference.mRefNum), incoming);
    bases.prepareExchange();
    ASSERT_TRUE(bases.exchange()); ASSERT_TRUE(cells.exchange());
    EXPECT_EQ(model.getPtr(reference.mRefNum), old);
    EXPECT_EQ(store.get<ESM::Weapon>().search(weapon.mId), oldBase);
    ASSERT_TRUE(bases.exchange()); ASSERT_TRUE(cells.exchange());
    EXPECT_EQ(model.getPtr(reference.mRefNum), incoming);
    EXPECT_EQ(store.get<ESM::Weapon>().search(weapon.mId), newBase);
    // Dispose candidate reference users before their base records are released.
    ASSERT_TRUE(cells.restore()); ASSERT_TRUE(bases.restore());
    EXPECT_EQ(&model.getDraftCell(), oldCell); EXPECT_EQ(model.getPtr(reference.mRefNum), old);
    EXPECT_EQ(old.get<ESM::Weapon>()->mBase, store.get<ESM::Weapon>().search(weapon.mId));
    EXPECT_EQ(old.get<ESM::Weapon>()->mBase->mName, "old base");
}

TEST(MWWorldStoreRetentionTest, ExchangePreservesMixedLegacyCellNodesWithPreparedTransferCapacity)
{
    MWWorld::ESMStore store;
    ESM::Cell immutable{}; immutable.blank(); immutable.updateId(); immutable.mName = "immutable exterior";
    loadEsmStore(0, getEsmFile(immutable, false, ESM::CurrentContentFormatVersion), store);
    store.setUp();
    const auto* staticCell = store.get<ESM::Cell>().search(immutable.mId);
    ASSERT_NE(staticCell, nullptr);
    ESM::Cell cell{}; cell.blank(); cell.mData.mX = 10; cell.mData.mY = 20; cell.updateId(); cell.mName = "outgoing";
    const auto id = cell.mId;
    const auto* original = store.getWritable<ESM::Cell>().insert(cell);
    auto runtime = store.retainRuntime();
    EXPECT_FALSE(runtime.canExchange()); EXPECT_FALSE(runtime.exchange());
    EXPECT_THROW(runtime.prepareExchange(), std::logic_error);
    ASSERT_TRUE(runtime.detach());
    std::vector<const ESM::Cell*> incoming;
    for (int i = 0; i < 128; ++i)
    {
        cell.mData.mX = 10 + i; cell.updateId(); cell.mName = "incoming";
        incoming.push_back(store.getWritable<ESM::Cell>().insert(cell));
    }
    EXPECT_FALSE(runtime.canExchange()); EXPECT_FALSE(runtime.exchange());
    EXPECT_EQ(store.get<ESM::Cell>().search(id), incoming.front());
    runtime.prepareExchange(); ASSERT_TRUE(runtime.canExchange());
    for (int i = 0; i < 4; ++i)
    {
        ASSERT_TRUE(runtime.exchange());
        EXPECT_EQ(store.get<ESM::Cell>().search(id), original);
        EXPECT_EQ(original->mName, "outgoing");
        EXPECT_EQ(store.get<ESM::Cell>().search(immutable.mId), staticCell);
        ASSERT_TRUE(runtime.exchange());
        for (int x = 0; x < 128; ++x)
            EXPECT_EQ(store.get<ESM::Cell>().search(10 + x, 20), incoming[x]);
        EXPECT_EQ(store.get<ESM::Cell>().search(immutable.mId), staticCell);
    }
    ASSERT_TRUE(runtime.exchange());
    ASSERT_TRUE(runtime.restore());
    EXPECT_EQ(store.get<ESM::Cell>().search(id), original);
    EXPECT_EQ(store.get<ESM::Cell>().search(immutable.mId), staticCell);
    EXPECT_FALSE(store.get<ESM::Cell>().search(11, 20));
}

TEST(MWWorldStoreRetentionTest, ExchangeKeepsClearAndPublicationGenerationsInTheirRuntime)
{
    MWWorld::ESMStore store;
    ESM::NPC player{}; player.blank(); player.mId = ESM::RefId::stringRefId("Player");
    store.insertStatic(player);
    auto runtime = store.retainRuntime(); ASSERT_TRUE(runtime.detach());
    store.clearDynamic();
    auto incoming = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    runtime.prepareExchange(); ASSERT_TRUE(runtime.exchange());
    store.clearDynamic(); // this is the outgoing runtime's first clear, not the incoming second clear
    EXPECT_FALSE(incoming.commit());
    ASSERT_TRUE(runtime.exchange());
    store.clearDynamic(); ASSERT_TRUE(incoming.commit());
    auto next = store.prepareDynamicRecords(std::make_unique<MWWorld::ESMStore>());
    ASSERT_TRUE(runtime.exchange()); runtime.discard();
    store.clearDynamic(); EXPECT_TRUE(next.commit());
}

TEST(MWWorldStoreTest, tes4QuestDialogueConditionsResolveMastersOverridesCompressionAndDeletion)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm", 1}, {"other.esm", 2}, {"patch.esp", 3}};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, std::uint32_t reference, bool patch, bool deleted, bool compressed) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        ESM4::AIPackage::CTDA condition{};
        condition.fnIndex = 72; condition.param1 = reference; condition.param2 = 0x11223344;
        condition.compValue = 1;
        if (patch)
        {
            condition.condition = 4;
            const std::uint32_t global = 0x01000899;
            std::memcpy(&condition.compValue, &global, sizeof(global));
        }
        std::string payload = sub(ESM::fourCC("DATA"), std::string("\x01\x32", 2))
            + sub(ESM::fourCC("CTDA"), bytes(condition));
        if (patch)
        {
            condition.fnIndex = 77;
            payload += sub(ESM::fourCC("INDX"), bytes(std::uint16_t{10}))
                + sub(ESM::fourCC("CTDA"), bytes(condition));
        }
        std::uint32_t flags = deleted ? ESM4::Rec_Deleted : 0u;
        if (deleted) payload.clear();
        else if (compressed)
        {
            uLongf length = compressBound(payload.size());
            std::string encoded(length, '\0');
            ASSERT_EQ(compress2(reinterpret_cast<Bytef*>(encoded.data()), &length,
                reinterpret_cast<const Bytef*>(payload.data()), payload.size(), Z_BEST_SPEED), Z_OK);
            encoded.resize(length);
            payload = bytes(static_cast<std::uint32_t>(payload.size())) + encoded;
            flags |= ESM4::Rec_Compressed;
        }
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, ESM4::Rec_ESM, header)
            + record(ESM4::REC_QUST, form, flags, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name)); reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 0x810, false, false, true);
    load("other.esm", {}, 0x800, 0x820, false, false, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Quest>(base), nullptr);
    ASSERT_EQ(store.search<ESM4::Quest>(base)->mDialogueConditions.size(), 1u);
    EXPECT_EQ(store.search<ESM4::Quest>(base)->mDialogueConditions[0].mParameter1.mReferenceKey,
        ESM::FormKey::content("base.esm", 0x810));
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 0x888, true, false, false);
    const auto* winning = store.search<ESM4::Quest>(base); ASSERT_NE(winning, nullptr);
    ASSERT_EQ(winning->mDialogueConditions.size(), 1u);
    ASSERT_EQ(winning->mTargetConditions.size(), 2u);
    EXPECT_EQ(winning->mDialogueConditions[0].mParameter1.mReferenceKey, ESM::FormKey::content("other.esm", 0x888));
    EXPECT_EQ(winning->mDialogueConditions[0].mComparisonGlobalKey, ESM::FormKey::content("base.esm", 0x899));
    EXPECT_EQ(winning->mDialogueConditions[0].mParameter2.mRaw, 0x11223344u);
    EXPECT_EQ(store.search<ESM4::Quest>(other)->mDialogueConditions[0].mParameter1.mReferenceKey,
        ESM::FormKey::content("other.esm", 0x820));
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 0, false, true, false);
    EXPECT_EQ(store.search<ESM4::Quest>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Quest>(other), nullptr);
}

TEST(MWWorldStoreTest, tes4DialogueTopicIndexReplaysMasterRemappingOverridesAndDeletion)
{
    const auto bytes=[](const auto& v){return std::string(reinterpret_cast<const char*>(&v),sizeof(v));};
    const auto sub=[&](std::uint32_t tag,const std::string& data){return bytes(tag)+bytes(static_cast<std::uint16_t>(data.size()))+data;};
    const auto record=[&](std::uint32_t tag,std::uint32_t id,std::uint32_t flags,const std::string& data){
        return bytes(tag)+bytes(static_cast<std::uint32_t>(data.size()))+bytes(flags)+bytes(id)+bytes(std::uint32_t{})+data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string,int> indices{{"base.esm",1},{"other.esm",2},{"patch.esp",3}};
    const auto load=[&](const std::string& file,const std::vector<std::string>& masters,
                        std::uint32_t id,std::uint32_t quest,std::optional<std::uint32_t> previous,bool deleted){
        auto header=sub(ESM::fourCC("HEDR"),bytes(1.f)+bytes(std::uint32_t{1})+bytes(std::uint32_t{0x900}));
        for(const auto& master:masters)header+=sub(ESM::fourCC("MAST"),master+'\0')+sub(ESM::fourCC("DATA"),std::string(8,'\0'));
        auto data=sub(ESM::fourCC("QSTI"),bytes(quest));
        if(previous)data+=sub(ESM::fourCC("PNAM"),bytes(*previous));
        const auto info=record(ESM4::REC_INFO,id,deleted?static_cast<std::uint32_t>(ESM4::Rec_Deleted):0u,deleted?std::string{}:data);
        const auto group=bytes(ESM::fourCC("GRUP"))+bytes(static_cast<std::uint32_t>(20+info.size()))
            +bytes(std::uint32_t{0x01000900})+bytes(std::uint32_t{7})+bytes(std::uint32_t{})+info;
        // The patch reverses the two masters relative to global load order.
        auto stream=std::make_unique<std::stringstream>(record(ESM4::REC_TES4,0,1,header)+group,std::ios::in|std::ios::binary);
        ESM4::Reader reader(std::move(stream),file,nullptr,nullptr,true);
        reader.setModIndex(indices.at(file));reader.updateModIndices(indices);
        store.loadESM4(reader,&dummyListener);
    };
    const std::vector<std::string> masters{"other.esm","base.esm"};
    load("base.esm",{},0x801,0x800,std::nullopt,false);
    load("base.esm",{},0x802,0x800,std::nullopt,true);
    load("patch.esp",masters,0x01000801,0x01000800,std::nullopt,false);
    load("patch.esp",masters,0x01000802,0x01000800,0,false);
    load("patch.esp",masters,0x01000801,0x01000800,std::nullopt,false);
    const auto topic=ESM::FormKey::content("base.esm",0x900);
    const auto a=ESM::FormKey::content("base.esm",0x801),b=ESM::FormKey::content("base.esm",0x802);
    ASSERT_NE(store.getEsm4DialogueTopics().find(topic),nullptr);
    const auto& groups=*store.getEsm4DialogueTopics().find(topic);
    ASSERT_EQ(groups.size(),1u);
    EXPECT_EQ(groups[0].mQuest,ESM::FormKey::content("base.esm",0x800));
    EXPECT_EQ(groups[0].mInfos,(std::vector<ESM::FormKey>{b,a}));
    ASSERT_TRUE(store.search<ESM4::DialogInfo>(b)->mPreviousInfoKey);
    EXPECT_TRUE(store.search<ESM4::DialogInfo>(b)->mPreviousInfoKey->isNull());
    EXPECT_EQ(store.search<ESM4::DialogInfo>(b)->mQuest,(ESM::FormId{0x800,1}));
    load("patch.esp",masters,0x01000802,0x01000800,std::nullopt,true);
    EXPECT_EQ(store.search<ESM4::DialogInfo>(b),nullptr);
    EXPECT_EQ(groups[0].mInfos,(std::vector<ESM::FormKey>{b,a}));
    load("patch.esp",masters,0x01000802,0x01000800,std::nullopt,false);
    EXPECT_NE(store.search<ESM4::DialogInfo>(b),nullptr);
    EXPECT_EQ(groups[0].mInfos,(std::vector<ESM::FormKey>{b,a}));
}

TEST(MWWorldStoreTest, tes4LevelledSpellsRemapEntryKeysAndRetainWinningDeletion)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{{"base.esm", 0}, {"other.esm", 1}, {"patch.esp", 2}};
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, std::uint32_t child, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{1}) + bytes(std::uint32_t{0x900}));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        const auto entry = bytes(std::uint16_t{1}) + bytes(std::uint16_t{0xcdcd}) + bytes(child)
            + bytes(std::uint16_t{1}) + bytes(std::uint16_t{0xabab});
        const auto payload = deleted ? std::string{} : sub(ESM::fourCC("LVLD"), bytes(std::uint8_t{90}))
            + sub(ESM::fourCC("LVLF"), bytes(std::uint8_t{3})) + sub(ESM::fourCC("LVLO"), entry);
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_LVSP, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload),
            std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name)); reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 0x900, false);
    load("other.esm", {}, 0x800, 0x900, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::LevelledSpell>(base), nullptr);
    ASSERT_NE(store.search<ESM4::LevelledSpell>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::LevelledSpell>(base)->mEntries[0].mSpellKey,
        ESM::FormKey::content("base.esm", 0x900));
    EXPECT_EQ(store.search<ESM4::LevelledSpell>(other)->mEntries[0].mSpellKey,
        ESM::FormKey::content("other.esm", 0x900));
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 0x00000901, false);
    const auto* winning = store.search<ESM4::LevelledSpell>(base);
    ASSERT_NE(winning, nullptr); ASSERT_EQ(winning->mEntries.size(), 1);
    EXPECT_EQ(winning->mEntries[0].mSpellKey, ESM::FormKey::content("other.esm", 0x901));
    EXPECT_EQ(winning->mEntries[0].mSpell, (ESM::FormId{0x901, 1}));
    EXPECT_EQ(winning->mSubRecords[2].mData[2], 0xcd);
    EXPECT_EQ(winning->mSubRecords[2].mData[10], 0xab);
    EXPECT_EQ(store.search<ESM4::LevelledSpell>(other)->mEntries[0].mSpellKey,
        ESM::FormKey::content("other.esm", 0x900));
    load("patch.esp", {"other.esm", "base.esm"}, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::LevelledSpell>(base), nullptr);
    EXPECT_NE(store.search<ESM4::LevelledSpell>(other), nullptr);
    const auto* winner = store.getFormKeyIndex().winner(base);
    ASSERT_NE(winner, nullptr); EXPECT_TRUE(winner->mDeleted); EXPECT_EQ(winner->mRecordType, ESM4::REC_LVSP);
}

TEST(MWWorldStoreTest, tes4PotionEffectsUseWinningMasterKeysAndDeletionTombstones)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{ { "base.esm", 0 }, { "other.esm", 1 }, { "patch.esp", 2 } };
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, unsigned char chance, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{ 1 }) + bytes(std::uint32_t{ 0x900 }));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        const auto effect = bytes(ESM::fourCC("REHE")) + bytes(std::uint32_t{chance})
            + bytes(std::uint32_t{0}) + bytes(std::uint32_t{0})
            + bytes(std::uint32_t{0}) + bytes(std::uint32_t{8});
        const auto payload = deleted ? std::string{}
            : sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REHE"))) + sub(ESM::fourCC("EFIT"), effect);
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_ALCH, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 25, false);
    load("other.esm", {}, 0x800, 50, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Potion>(base), nullptr);
    ASSERT_NE(store.search<ESM4::Potion>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::Potion>(base)->mEffects.at(0).mMagnitude, 25);
    // The file's master order differs from global load order.
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 75, false);
    EXPECT_EQ(store.search<ESM4::Potion>(base)->mEffects.at(0).mMagnitude, 75);
    EXPECT_EQ(store.search<ESM4::Potion>(other)->mEffects.at(0).mMagnitude, 50);
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::Potion>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Potion>(other), nullptr);
}


TEST(MWWorldStoreTest, tes4IngredientEffectsUseWinningMasterKeysAndDeletionTombstones)
{
    const auto bytes = [](const auto& value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    const auto sub = [&](std::uint32_t tag, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    };
    const auto record = [&](std::uint32_t tag, std::uint32_t id, std::uint32_t flags, const std::string& data) {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags)
            + bytes(id) + bytes(std::uint32_t{}) + data;
    };
    MWWorld::ESMStore store;
    const std::map<std::string, int> indices{ { "base.esm", 0 }, { "other.esm", 1 }, { "patch.esp", 2 } };
    const auto load = [&](const std::string& name, const std::vector<std::string>& masters,
                          std::uint32_t form, unsigned char chance, bool deleted) {
        auto header = sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(std::uint32_t{ 1 }) + bytes(std::uint32_t{ 0x900 }));
        for (const auto& master : masters)
            header += sub(ESM::fourCC("MAST"), master + '\0') + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
        const auto effect = bytes(ESM::fourCC("REFA")) + bytes(std::uint32_t{chance})
            + bytes(std::uint32_t{0}) + bytes(std::uint32_t{0})
            + bytes(std::uint32_t{0}) + bytes(std::uint32_t{8});
        const auto payload = deleted ? std::string{}
            : sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REFA"))) + sub(ESM::fourCC("EFIT"), effect);
        auto stream = std::make_unique<std::stringstream>(record(ESM4::REC_TES4, 0, 1, header)
            + record(ESM4::REC_INGR, form, deleted ? static_cast<std::uint32_t>(ESM4::Rec_Deleted) : 0u, payload), std::ios::in | std::ios::binary);
        ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
        reader.setModIndex(indices.at(name));
        reader.updateModIndices(indices);
        store.loadESM4(reader, &dummyListener);
    };
    load("base.esm", {}, 0x800, 25, false);
    load("other.esm", {}, 0x800, 50, false);
    const auto base = ESM::FormKey::content("base.esm", 0x800);
    const auto other = ESM::FormKey::content("other.esm", 0x800);
    ASSERT_NE(store.search<ESM4::Ingredient>(base), nullptr);
    ASSERT_NE(store.search<ESM4::Ingredient>(other), nullptr);
    EXPECT_EQ(store.search<ESM4::Ingredient>(base)->mEffects.at(0).mMagnitude, 25);
    // The file's master order differs from global load order.
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 75, false);
    EXPECT_EQ(store.search<ESM4::Ingredient>(base)->mEffects.at(0).mMagnitude, 75);
    EXPECT_EQ(store.search<ESM4::Ingredient>(other)->mEffects.at(0).mMagnitude, 50);
    load("patch.esp", { "other.esm", "base.esm" }, 0x01000800, 0, true);
    EXPECT_EQ(store.search<ESM4::Ingredient>(base), nullptr);
    EXPECT_NE(store.search<ESM4::Ingredient>(other), nullptr);
}
