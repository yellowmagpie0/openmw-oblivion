#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/input/playeractions.hpp>
#include <apps/openmw/mwworld/playeractions.hpp>
#include <apps/openmw/mwgui/consolerules.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <apps/openmw/mwclass/ingredient.hpp>
#include <apps/openmw/mwclass/clothing.hpp>
#include <apps/openmw/mwclass/potion.hpp>
#include <apps/openmw/mwclass/repair.hpp>
#include <apps/openmw/mwclass/weapon.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <components/esm3/cellstate.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/esmreader.hpp>
#include <sstream>
#include "games/oblivion/mechanics/oblivionai.hpp"
#include "apps/openmw/mwclass/misc.hpp"
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadpack.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/script.hpp>
#include <games/oblivion/rules/aiphase.hpp>
#include <gtest/gtest.h>

#include "oblivionworldfixture.hpp"
#include "inventorywindowmanager.hpp"
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include <games/oblivion/mechanics/actors.hpp>
#include <apps/openmw/mwgui/containeritemmodel.hpp>
#include <apps/openmw/mwgui/inventoryitemmodel.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include "games/oblivion/world/oblivioninteraction.hpp"
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/ui/itemdetails.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcrea.hpp>
#include "apps/openmw/mwclass/npc.hpp"
#include "games/oblivion/classes/oblivionnpc.hpp"
#include "games/oblivion/classes/esm4interactive.hpp"
#include "apps/openmw/mwworld/cellstore.hpp"
#include "apps/openmw/mwworld/inventorystore.hpp"
#include "games/oblivion/scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/world/obliviontrespass.hpp>
#include "apps/openmw/mwworld/esmstore.hpp"
#include "apps/openmw/mwworld/player.hpp"
#include "apps/openmw/mwworld/worldmodel.hpp"
#include "apps/openmw/mwworld/globalvariablename.hpp"
#include <components/esm4/common.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadregn.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadrace.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/state/saveversion.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/loadrace.hpp>

#include <algorithm>
#include <array>
#include <tuple>

namespace
{
    template <class T> std::string bytes(const T& value)
    { return {reinterpret_cast<const char*>(&value), sizeof(value)}; }

    std::string sub(std::uint32_t tag, const std::string& data)
    { return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data; }

    std::string record(std::uint32_t tag, std::uint32_t id, const std::string& data, std::uint32_t flags = 0)
    { return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(flags) + bytes(id) + bytes(0u) + data; }

    std::string group(unsigned kind, unsigned label, const std::string& data)
    { return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
        + bytes(label) + bytes(kind) + bytes(0u) + data; }

    ESM::FormKey key(unsigned value) { return ESM::FormKey::content("headless.esm", value); }
    ObScript::Value ref(unsigned value) { return ObScript::ReferenceValue{key(value), {}}; }

    std::string ownershipRecords()
    {
        const std::array<float, 6> position{};
        return record(ESM4::REC_FACT, 0xb03, sub(ESM::fourCC("EDID"), std::string("OwnerFaction\0", 13))
                + sub(ESM::fourCC("DATA"), std::string(1, '\0')))
            + record(ESM4::REC_DOOR, 0xb01, sub(ESM::fourCC("EDID"), std::string("OwnedDoor\0", 10)))
            + group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xb00,
                sub(ESM::fourCC("EDID"), std::string("OwnershipRoom\0", 14))
                + sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))))
            + group(6, 0xb00, group(9, 0xb00, record(ESM4::REC_REFR, 0xb02,
                sub(ESM::fourCC("NAME"), bytes(0xb01u)) + sub(ESM::fourCC("DATA"), bytes(position)))));
    }

    void setupPlayer(MWWorld::World& world)
    {
        MWClass::Npc::registerSelf();
        MWClass::OblivionNpc::registerSelf();
        MWClass::ESM4Door::registerSelf();
        world.setupPlayer();
        ESM::FormKeyResolver resolver(world.getContentFiles());
        auto& store = world.getStore();
        ESM4::Race race{};
        race.mId = *resolver.toFormId(key(0xb04));
        race.mAttribMale = race.mAttribFemale = {40,40,40,40,40,40,40,40};
        store.getWritable<ESM4::Race>().insertStatic(race, key(0xb04));
        ESM4::Class characterClass{};
        characterClass.mId = *resolver.toFormId(key(0xb05));
        characterClass.mData.mFavoredAttributes = {0,1};
        for (std::size_t i=0;i<7;++i) characterClass.mData.mMajorSkills[i] = 12+i;
        store.getWritable<ESM4::Class>().insertStatic(characterClass, key(0xb05));
        ESM::Race sharedRace;
        sharedRace.blank(); sharedRace.mId = ESM::RefId(race.mId);
        store.getWritable<ESM::Race>().insertStatic(sharedRace);
        ESM::Class sharedClass;
        sharedClass.blank(); sharedClass.mId = ESM::RefId(characterClass.mId);
        store.getWritable<ESM::Class>().insertStatic(sharedClass);
        auto player = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        player.mRace = sharedRace.mId;
        player.mClass = sharedClass.mId;
        auto metadata = store.preparePlayerRecord(player);
        world.getPlayer().set(metadata.commit());
        auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
        world.getPlayer().setCell(&room);
        const auto door = room.getPtr(ESM::RefId(*resolver.toFormId(key(0xb01))));
        if (door.isEmpty()) throw std::runtime_error("ownership fixture has no native door");
        world.getWorldModel().registerPtr(door);
    }
}

TEST(OblivionOwnership, ConsoleChecksSelectedAndExplicitOwnersBeforeChangingThePlacement)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownershipRecords(), 4);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_NE(run, nullptr);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto door = world.getWorldModel().getResidentPtr(*resolver.toFormId(key(0xb02)));
    ASSERT_FALSE(door.isEmpty());
    EXPECT_EQ(run("player.IsRidingHorse", door), "IsRidingHorse >> 0.00");
    EXPECT_EQ(run("IsPlayersLastRiddenHorse", door), "IsPlayersLastRiddenHorse >> 0.00");
    EXPECT_EQ(run("IsOwner", door), "IsOwner >> 0.00");
    EXPECT_EQ(run("b02.SetOwnership OwnerFaction", {}), "");
    EXPECT_EQ(run("IsOwner b03", door), "IsOwner >> 1.00");
    EXPECT_THROW(run("SetOwnership b01", door), std::runtime_error);
    EXPECT_THROW(run("SetOwnership 0 800", door), std::runtime_error);
    EXPECT_THROW(run("ClearOwnership b03", door), std::runtime_error);
    EXPECT_EQ(run("IsOwner OwnerFaction", door), "IsOwner >> 1.00");
    EXPECT_EQ(run("SetOwnership", door), "");
    EXPECT_EQ(run("IsOwner 0", door), "IsOwner >> 1.00");
    EXPECT_EQ(run("IsOwner 800", door), "IsOwner >> 1.00");
    EXPECT_EQ(run("ClearOwnership", door), "");
    EXPECT_EQ(run("IsOwner", door), "IsOwner >> 0.00");
    EXPECT_EQ(run("SetOwnership 00000000", door), "");
    EXPECT_EQ(run("IsOwner", door), "IsOwner >> 1.00");
}

TEST(OblivionOwnership, ScriptRenamesTheCellDisplayWithoutChangingItsIdentity)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownershipRecords(), 4);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    auto& host = *MWWorld::scriptHost(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    const auto identity = room.getCell()->getEsm4().mEditorId;

    EXPECT_EQ(ObScript::asInteger(
        host.call("SetCellFullName", {}, {ref(0xb00), std::string("Bought room")}, {}, {})), 0);
    EXPECT_EQ(world.getCellName(&room), "Bought room");
    EXPECT_EQ(room.getCell()->getEsm4().mEditorId, identity);
    EXPECT_THROW(host.call("SetCellFullName", {}, {ref(0xb01), std::string("Invalid")}, {}, {}),
        ObScript::RuntimeError);

    auto state = MWWorld::Game::captureRuntimeState(world);
    const auto restored = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
    EXPECT_EQ(restored.mCellDisplayNames.at(key(0xb00)), "Bought room");
    EXPECT_EQ(restored.canonicalJson(), state.canonicalJson());
    state.mVersion = ESM4::SaveVersion::CellDisplayNames - 1;
    EXPECT_THROW(state.serializeBinary(), std::runtime_error);
}

TEST(OblivionOwnership, ScriptOwnerUsesFactionOrNpcBaseAndSurvivesNativeEncodingWithShiftedContent)
{
    for (bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        TestingOpenMW::NativeWorldFixture fixture(shifted, false, false, {}, {}, ownershipRecords(), 4);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        auto& host = *MWWorld::scriptHost(world);
        ESM::FormKeyResolver resolver(world.getContentFiles());
        const auto placed = *resolver.toFormId(key(0xb02));
        const auto isOwner = [&](const std::vector<ObScript::Value>& arguments) {
            return ObScript::asInteger(host.call("IsOwner", ref(0xb02), arguments, {}, {}));
        };
        EXPECT_EQ(isOwner({ref(0xb03)}), 0);
        EXPECT_EQ(isOwner({}), 0);
        EXPECT_EQ(ObScript::asInteger(host.call("SetOwnership", ref(0xb02), {ref(0xb03)}, {}, {})), 0);
        EXPECT_EQ(isOwner({ref(0xb03)}), 1);
        EXPECT_EQ(isOwner({ref(0xb02)}), 0);
        EXPECT_EQ(isOwner({}), 0);
        const auto ptr = world.getWorldModel().getPtr(placed);
        ASSERT_FALSE(ptr.isEmpty());
        EXPECT_EQ(ptr.getCellRef().getOwner(), ESM::RefId(*resolver.toFormId(key(0xb03))));
        auto state = MWWorld::Game::captureRuntimeState(world);
        auto restored = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
        const auto owner = std::ranges::find(restored.mReferences, key(0xb02), &ESM4::RuntimeReferenceState::mKey);
        ASSERT_NE(owner, restored.mReferences.end());
        EXPECT_EQ(owner->mOwner, key(0xb03));
        // The omitted/zero optional owner means the Player's NPC base, not
        // its runtime reference identity or the target's base.
        for (const auto& arguments : {std::vector<ObScript::Value>{}, std::vector<ObScript::Value>{std::int64_t{0}}})
        {
            host.call("SetOwnership", ref(0xb02), arguments, {}, {});
            EXPECT_EQ(isOwner(arguments), 1);
            EXPECT_EQ(isOwner({ref(0x800)}), 1);
            EXPECT_EQ(isOwner({ref(0xb03)}), 0);
            EXPECT_EQ(ptr.getCellRef().getOwner(), ESM::RefId(*resolver.toFormId(key(0x800))));
            state = MWWorld::Game::captureRuntimeState(world);
            restored = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
            const auto current = std::ranges::find(restored.mReferences, key(0xb02), &ESM4::RuntimeReferenceState::mKey);
            ASSERT_NE(current, restored.mReferences.end());
            EXPECT_EQ(current->mOwner, key(0x800));
        }
        host.call("ClearOwnership", ref(0xb02), {}, {}, {});
        EXPECT_EQ(isOwner({}), 0);
        EXPECT_EQ(isOwner({ref(0xb03)}), 0);
    }
}

TEST(OblivionOwnership, StolenIconFollowsEachCarriedStackAcrossShiftedContent)
{
    const auto records = ownershipRecords() + record(ESM4::REC_MISC, 0xb52,
        sub(ESM::fourCC("EDID"), std::string("TestToken") + '\0')
        + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(1.f)));
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, records, 5);
    auto& world = fixture.mWorld;
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto token = ESM::RefId(*resolver.toFormId(key(0xb52)));
    const auto faction = ESM::RefId(*resolver.toFormId(key(0xb03)));
    for (const auto& owner : {ESM::FormKey{}, key(0x800), key(0xb03)})
        ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xb52), 1, owner), 1);

    int stacks = 0;
    const auto player = world.getPlayerPtr();
    for (const auto& item : player.getClass().getContainerStore(player))
    {
        if (item.getCellRef().getRefId() != token)
            continue;
        ++stacks;
        const bool stolen = item.getCellRef().getOwner() == faction;
        EXPECT_EQ(MWWorld::oblivionItemIsStolen(world, item), stolen);
        EXPECT_EQ(Oblivion::Ui::itemStatus(world, item, false, true).mFlags, stolen ? 1 : 0);
        EXPECT_EQ(Oblivion::Ui::itemStatus(world, item, true, true).mFlags, stolen ? 9 : 8);
        EXPECT_EQ(Oblivion::Ui::itemStatus(world, item, false, false).mFlags, 0);
        if (item.getCellRef().getOwner().empty())
        {
            // NPC::ensureCustomData passes this ID into the initial fill.
            const auto owner = player.getCellRef().getRefId();
            ASSERT_EQ(owner, ESM::RefId::stringRefId("Player"));
            item.getCellRef().setOwner(owner);
            EXPECT_FALSE(MWWorld::oblivionItemIsStolen(world, item));
            EXPECT_EQ(Oblivion::Ui::itemStatus(world, item, false, true).mFlags, 0);
            EXPECT_EQ(Oblivion::Ui::itemStatus(world, item, true, true).mFlags, 8);
            item.getCellRef().setOwner({});
        }
    }
    EXPECT_EQ(stacks, 3);
}

TEST(OblivionOwnership, InvalidOwnerKindsAndArgumentsRejectWithoutChangingOwnership)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, ownershipRecords(), 4);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    auto& host = *MWWorld::scriptHost(world);
    host.call("SetOwnership", ref(0xb02), {ref(0xb03)}, {}, {});
    const auto before = MWWorld::Game::captureRuntimeState(world).mReferences;
    for (const auto& arguments : {std::vector<ObScript::Value>{ref(0xb01)},
             std::vector<ObScript::Value>{ref(0xb02)}, std::vector<ObScript::Value>{std::string("UnknownOwner")},
             std::vector<ObScript::Value>{std::int64_t{1}}, std::vector<ObScript::Value>{ref(0xb03), ref(0xb03)}})
    {
        EXPECT_THROW(host.call("SetOwnership", ref(0xb02), arguments, {}, {}), ObScript::RuntimeError);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).mReferences, before);
    }
}

namespace
{
    std::string exitRecords(std::uint16_t sourceFlags, std::uint16_t destinationFlags,
        std::uint8_t level, bool missingDestination)
    {
        const std::array<float, 6> position{};
        std::string teleport = bytes(missingDestination ? 0xdeadu : 0xb12u) + bytes(position);
        std::string lock(12, '\0'); lock[0] = static_cast<char>(level);
        return record(ESM4::REC_FACT, 0xb03, sub(ESM::fourCC("EDID"), std::string("OwnerFaction\0", 13))
                + sub(ESM::fourCC("DATA"), std::string(1, '\0')))
            + record(ESM4::REC_DOOR, 0xb01, sub(ESM::fourCC("EDID"), std::string("OwnedDoor\0", 10)))
            + group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xb00,
                sub(ESM::fourCC("EDID"), std::string("OwnershipRoom\0", 14))
                + sub(ESM::fourCC("DATA"), bytes(sourceFlags))
                + sub(ESM::fourCC("XOWN"), bytes(0xb03u))))
            + group(6, 0xb00, group(9, 0xb00, record(ESM4::REC_REFR, 0xb02,
                sub(ESM::fourCC("NAME"), bytes(0xb01u)) + sub(ESM::fourCC("DATA"), bytes(position))
                + sub(ESM::fourCC("XTEL"), teleport) + sub(ESM::fourCC("XLOC"), lock))))
            + group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xb10,
                sub(ESM::fourCC("EDID"), std::string("ExitRoom\0", 9))
                + sub(ESM::fourCC("DATA"), bytes(destinationFlags))))
            + group(6, 0xb10, group(9, 0xb10, record(ESM4::REC_REFR, 0xb12,
                sub(ESM::fourCC("NAME"), bytes(0xb01u)) + sub(ESM::fourCC("DATA"), bytes(position)))));
    }
}

TEST(OblivionOwnership, PlayerTrespassExitUsesResolvedDestinationAndPreservesLock)
{
    for (bool shifted : {false, true})
        for (const auto flags : {0, ESM4::CELL_Interior | ESM4::CELL_Public,
                 int(ESM4::CELL_Interior), ESM4::CELL_Interior | ESM4::CELL_HandChgd})
            for (unsigned level : {40, 100, 101})
            {
                SCOPED_TRACE(::testing::Message() << shifted << ":" << flags << ":" << level);
                TestingOpenMW::NativeWorldFixture fixture(shifted, false, false, {}, {},
                    exitRecords(ESM4::CELL_Interior, flags, level, false), 6);
                auto& world = fixture.mWorld;
                setupPlayer(world);
                const auto player = world.getPlayerPtr();
                const auto door = world.getWorldModel().getPtr(*ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb02)));
                ASSERT_TRUE(door.getCellRef().isLocked());
                ASSERT_EQ(MWWorld::oblivionActorTrespassing(world, player, {}, key(0xb00)), true);
                const auto before = MWWorld::Game::captureRuntimeState(world).serializeBinary();
                EXPECT_EQ(MWWorld::oblivionPlayerHasDoorExitPermission(world, door, player),
                    level != 100 && (!(flags & ESM4::CELL_Interior) || (flags & ESM4::CELL_Public)));
                EXPECT_FALSE(MWWorld::oblivionPlayerHasDoorExitPermission(world, door, {}));
                ESM4::ActorCharacter placed{};
                placed.mId = *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xa00));
                placed.mFormKey = key(0xa00);
                const auto* base = world.getStore().search<ESM4::Npc>(key(0x800));
                placed.mBaseObj = base->mId;
                placed.mBaseKey = key(0x800);
                MWWorld::LiveCellRef<ESM4::Npc> npc(placed, base);
                EXPECT_FALSE(MWWorld::oblivionPlayerHasDoorExitPermission(world, door, MWWorld::Ptr(&npc, nullptr)));
                EXPECT_TRUE(door.getCellRef().isLocked());
                EXPECT_EQ(door.getCellRef().getLockLevel(), static_cast<int>(level));
                EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), before);
            }
}

TEST(OblivionOwnership, PlayerExitRejectsUnresolvedDestinationAndDoesNotGrantPublicCellPermission)
{
    for (const bool publicSource : {false, true})
        for (unsigned level : {40, 100})
        {
            TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {},
                exitRecords(ESM4::CELL_Interior | (publicSource ? ESM4::CELL_Public : 0),
                    ESM4::CELL_Interior | ESM4::CELL_Public, level, true), 6);
            auto& world = fixture.mWorld;
            setupPlayer(world);
            const auto door = world.getWorldModel().getPtr(*ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb02)));
            if (!publicSource && level != 100)
                EXPECT_THROW(MWWorld::oblivionPlayerHasDoorExitPermission(world, door, world.getPlayerPtr()), std::invalid_argument);
            else
                EXPECT_FALSE(MWWorld::oblivionPlayerHasDoorExitPermission(world, door, world.getPlayerPtr()));
            EXPECT_TRUE(door.getCellRef().isLocked());
        }
}

TEST(OblivionScriptGlobals, CalendarReadsLiveOwnerWithoutRequiringSaveReload)
{
    for (bool floatCalendar : {false, true})
    {
        SCOPED_TRACE(floatCalendar);
        std::string globals;
        const std::array<std::tuple<const char*, char, float>, 7> declarations{{
            {"GameDaysPassed", 's', 4}, {"GameHour", floatCalendar ? 'f' : 's', 13.5f},
            {"GameDay", 's', 30}, {"GameMonth", 's', 7}, {"GameYear", 's', 433},
            {"TimeScale", floatCalendar ? 'f' : 's', 30}, {"GameHourCounter", 's', 10}
        }};
        unsigned id = 0xc00;
        for (const auto& [name, type, value] : declarations)
            globals += record(ESM4::REC_GLOB, id++, sub(ESM::fourCC("EDID"), std::string(name) + '\0')
                + sub(ESM::fourCC("FNAM"), std::string(1, type)) + sub(ESM::fourCC("FLTV"), bytes(value)));
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, ownershipRecords() + globals, 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        auto& host = *MWWorld::scriptHost(world);
        // Creating script-owned state captures the old calendar projection.
        host.storeExternal("GameHourCounter", std::int64_t{11}, {});
        ASSERT_EQ(ObScript::asInteger(host.resolveName("GameDaysPassed", {})), 4);
        world.setGlobalInt(MWWorld::GlobalVariableName(std::string_view("GameDaysPassed")), 6);
        world.setGlobalFloat(MWWorld::GlobalVariableName(std::string_view("GameHour")), 18.75f);
        world.setGlobalInt(MWWorld::GlobalVariableName(std::string_view("GameDay")), 1);
        world.setGlobalInt(MWWorld::GlobalVariableName(std::string_view("GameMonth")), 8);
        world.setGlobalInt(MWWorld::GlobalVariableName(std::string_view("GameYear")), 434);
        world.setGlobalFloat(MWWorld::GlobalVariableName(std::string_view("TimeScale")), 60.f);
        const auto before = MWWorld::Game::captureRuntimeState(world).serializeBinary();
        EXPECT_EQ(ObScript::asInteger(host.resolveName("GameDaysPassed", {})), 6);
        EXPECT_DOUBLE_EQ(ObScript::asNumber(host.resolveName("GameHour", {})), 18.75);
        EXPECT_DOUBLE_EQ(ObScript::asNumber(host.call("getcurrenttime", {}, {}, {}, {})), 18.75);
        EXPECT_EQ(ObScript::asInteger(host.resolveName("GameDay", {})), 1);
        EXPECT_EQ(ObScript::asInteger(host.resolveName("GameMonth", {})), 8);
        EXPECT_EQ(ObScript::asInteger(host.resolveName("GameYear", {})), 434);
        EXPECT_DOUBLE_EQ(ObScript::asNumber(host.resolveName("TimeScale", {})), 60);
        EXPECT_EQ(ObScript::asInteger(host.resolveName("GameHourCounter", {})), 11);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), before);
    }
}

namespace
{
    std::string packageDoorRecords(unsigned owner, bool exteriorBoundary = false,
        const std::string& roomReferences = {}, const std::string& residentReferences = {})
    {
        const std::array<float, 6> position{};
        const auto cell = [&](unsigned id, const char* name, unsigned owningNpc, bool exterior = false) {
            const auto flags = exterior ? std::uint16_t{0} : std::uint16_t{ESM4::CELL_Interior};
            return group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, id,
                sub(ESM::fourCC("EDID"), std::string(name) + '\0')
                + sub(ESM::fourCC("DATA"), bytes(flags))
                + sub(ESM::fourCC("XOWN"), bytes(owningNpc))));
        };
        const auto door = [&](unsigned id, unsigned destination, unsigned level, unsigned lockKey = 0) {
            std::string data = sub(ESM::fourCC("NAME"), bytes(0xb01u))
                + sub(ESM::fourCC("DATA"), bytes(position));
            if (destination) data += sub(ESM::fourCC("XTEL"), bytes(destination) + bytes(position));
            if (level)
            {
                const auto lock = bytes(std::uint32_t(level)) + bytes(std::uint32_t(lockKey)) + bytes(std::uint32_t{0});
                data += sub(ESM::fourCC("XLOC"), lock);
            }
            return record(ESM4::REC_REFR, id, data);
        };
        return record(ESM4::REC_FACT, 0xb03, sub(ESM::fourCC("EDID"), std::string("PolicyOwners") + '\0')
                + sub(ESM::fourCC("DATA"), std::string(1, '\0')))
            + record(ESM4::REC_DOOR, 0xb01, sub(ESM::fourCC("EDID"), std::string("BoundaryDoor") + '\0'))
            + cell(0xb00, "OwnershipRoom", owner)
            + group(6, 0xb00, group(9, 0xb00,
                door(0xb02, 0xb12, exteriorBoundary ? 90 : 0, exteriorBoundary ? 0xb43 : 0)
                + door(0xb33, 0, 90) + roomReferences))
            + cell(0xb10, "OldResidentRoom", 0x800, exteriorBoundary)
            + group(6, 0xb10, group(9, 0xb10,
                door(0xb12, 0xb02, exteriorBoundary ? 0 : 30) + door(0xb35, 0xb36, 60) + door(0xb36, 0xb35, 0)
                + residentReferences))
            + cell(0xb21, "OldActorProjection", 0x800)
            + group(6, 0xb21, group(9, 0xb21, record(ESM4::REC_ACHR, 0xb20,
                    sub(ESM::fourCC("NAME"), bytes(0x800u))
                    + sub(ESM::fourCC("DATA"), bytes(position)))));
    }

    ESM4::RuntimeState packageArrivalState(MWWorld::World& world)
    {
        auto state = MWWorld::Game::captureRuntimeState(world);
        ESM4::RuntimeActorAiState actor;
        actor.mActor = key(0xb20); actor.mBase = key(0x800);
        actor.mPackage = key(0xb40);
        actor.mCell = actor.mLastValidCell = actor.mDestinationCell = key(0xb00);
        actor.mHasDestination = true;
        actor.mPackageType = ESM4::AIPackageType::Wander;
        actor.mProcedure = ESM4::PackageProcedure::Wander;
        actor.mSource = ESM4::PackageSource::Base;
        actor.mConditionResult = ESM4::ConditionResult::True;
        actor.mPhase = ESM4::PackagePhase::Arrive;
        actor.mTier = ESM4::ProcessTier::Low;
        actor.mDurationRemaining = 6;
        state.mActorAi = {actor};
        return state;
    }

    void installDoorPackage(MWWorld::World& world, std::uint32_t flags = 0x110)
    {
        ESM4::AIPackage package{};
        package.mId = *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb40));
        package.mFormKey = key(0xb40);
        package.mPackageType = ESM4::AIPackageType::Wander;
        package.mPackageFlags = ESM4::decodePackageFlags(flags);
        package.mScheduleData.mStartHour = -1;
        world.getStore().getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
        auto native = *world.getStore().search<ESM4::Npc>(key(0x800));
        native.mAIPackageKeys = {package.mFormKey};
        native.mRace = *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb04));
        native.mClass = *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb05));
        world.getStore().getWritable<ESM4::Npc>().insertStatic(native, native.mFormKey);
    }

    MWWorld::Ptr boundaryDoor(MWWorld::World& world, bool registerDoor = true)
    {
        auto& cell = world.getWorldModel().getCell(ESM::RefId(
            *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb10))));
        MWWorld::Ptr result;
        cell.forEach([&](const MWWorld::Ptr& ptr) {
            if (ptr.getCellRef().getFormKey() == key(0xb12)) result = ptr;
            return true;
        });
        if (result.isEmpty()) throw std::runtime_error("missing package boundary door");
        if (registerDoor) world.getWorldModel().registerPtr(result);
        return result;
    }
}

TEST(OblivionMap, CurrentAndRemoteCellNamesUseTheHighestPriorityContainingArea)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    MWClass::Npc::registerSelf();
    world.setupPlayer();
    ESM4::World space{};
    space.mId = { 0xb00, 0 };
    space.mFullName = "World";
    store.getWritable<ESM4::World>().insertStatic(space, key(0xb00));
    ESM4::Cell cell{};
    cell.mId = ESM::RefId(ESM::FormId{ 0xb01, 0 });
    cell.mFormKey = key(0xb01);
    cell.mParent = ESM::RefId(space.mId);
    cell.mParentKey = key(0xb00);
    const auto addRegion = [&](unsigned id, const char* name, std::uint8_t priority, float width) {
        ESM4::Region region;
        region.mId = { id, 0 };
        region.mWorldId = space.mId;
        region.mMapName = name;
        region.mMapPriority = priority;
        region.mAreas.emplace_back().mPoints = { { 0, 0 }, { width, 0 }, { width, 4096 }, { 0, 4096 } };
        store.getWritable<ESM4::Region>().insertStatic(region, key(id));
        cell.mRegions.push_back(region.mId);
    };
    addRegion(0xb02, "", 100, 4096);
    addRegion(0xb03, "A", 40, 3000);
    addRegion(0xb04, "B", 80, 1000);
    store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
    auto& exterior = world.getWorldModel().getCell(cell.mId);
    EXPECT_EQ(world.getCellName(&exterior), "A");
    world.getPlayer().setCell(&exterior);
    ESM::Position position{};
    position.pos[1] = 200.f;
    for (auto [x, expected] : { std::pair{ 900.f, "B" }, { 1001.f, "A" }, { 3500.f, "World" } })
    {
        position.pos[0] = x;
        world.getPlayerPtr().getRefData().setPosition(position);
        EXPECT_EQ(world.getCellName(&exterior), expected);
    }
    cell.mFullName = "Cell";
    EXPECT_EQ(world.getCellName(MWWorld::Cell(cell)), "Cell");
}

TEST(OblivionOwnership, ScriptedPublicCellChangesTrespassAndPersistsBothFlagValues)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, packageDoorRecords(0xb03), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto house = key(0xb00);
    const auto otherHouse = key(0xb10);
    const auto* otherCell = world.getStore().search<ESM4::Cell>(otherHouse);
    ASSERT_NE(otherCell, nullptr);
    const auto trespassing = [&](const ESM::FormKey& cell)
    { return MWWorld::oblivionActorTrespassing(world, world.getPlayerPtr(), {}, cell); };
    EXPECT_EQ(trespassing(house), true);
    auto& host = *MWWorld::scriptHost(world);
    host.call("SetCellPublicFlag", {}, {ref(0xb00), std::int64_t(1)}, {}, {});
    EXPECT_EQ(trespassing(house), false);
    EXPECT_EQ(MWWorld::Game::getCellFlags(world, *otherCell), ESM4::CELL_Interior);
    host.call("SetCellPublicFlag", {}, {ref(0xb10), std::int64_t(1)}, {}, {});
    host.call("SetCellPublicFlag", {}, {ref(0xb00), std::int64_t(-1)}, {}, {});
    EXPECT_EQ(trespassing(house), true);
    const auto state = MWWorld::Game::captureRuntimeState(world);
    const auto decoded = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
    EXPECT_FALSE(decoded.mCellPublicFlags.at(house));
    EXPECT_TRUE(decoded.mCellPublicFlags.at(otherHouse));
}

TEST(OblivionOwnership, ScriptedCellOwnerGrantsPlayerAccessAndPersists)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, packageDoorRecords(0xb03), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto house = key(0xb00);
    const auto* cell = world.getStore().search<ESM4::Cell>(house);
    ASSERT_NE(cell, nullptr);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto& room = world.getWorldModel().getCell(ESM::RefId(cell->mId));
    const auto player = world.getPlayerPtr();
    auto& host = *MWWorld::scriptHost(world);
    EXPECT_EQ(MWWorld::oblivionActorTrespassing(world, player, {}, house), true);
    EXPECT_FALSE(MWWorld::oblivionActorHasCellOwnershipClaim(world, player, room));

    host.call("SetCellOwnership", {}, {ref(0xb00)}, {}, {});
    EXPECT_EQ(MWWorld::Game::getCellOwner(world, *cell), resolver.toFormId(key(0x800)));
    EXPECT_EQ(MWWorld::oblivionActorTrespassing(world, player, {}, house), false);
    EXPECT_TRUE(MWWorld::oblivionActorHasCellOwnershipClaim(world, player, room));
    const auto state = MWWorld::Game::captureRuntimeState(world);
    const auto decoded = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
    EXPECT_EQ(decoded.mCellOwners.at(house), key(0x800));

    host.call("SetCellOwnership", {}, {ref(0xb00), ref(0xb03)}, {}, {});
    EXPECT_EQ(MWWorld::Game::getCellOwner(world, *cell), resolver.toFormId(key(0xb03)));
    EXPECT_EQ(MWWorld::oblivionActorTrespassing(world, player, {}, house), true);
    EXPECT_THROW(host.call("SetCellOwnership", {}, {ref(0xb00), ref(0xb01)}, {}, {}), ObScript::RuntimeError);
    EXPECT_EQ(MWWorld::Game::getCellOwner(world, *cell), resolver.toFormId(key(0xb03)));
}

static std::string ownedChestRecords()
{
    const auto placed = [](unsigned id, unsigned base) {
        return record(ESM4::REC_REFR, id, sub(ESM::fourCC("NAME"), bytes(base))
            + sub(ESM::fourCC("XOWN"), bytes(0xb03u))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})));
    };
    const auto chest = [](unsigned id, const char* editorId) {
        return record(ESM4::REC_CONT, id, sub(ESM::fourCC("EDID"), std::string(editorId) + '\0')
            + sub(ESM::fourCC("DATA"), std::string(1, '\0') + bytes(0.f)));
    };
    return packageDoorRecords(0x800, false, placed(0xb53, 0xb50) + placed(0xb54, 0xb51))
        + record(ESM4::REC_MISC, 0xb52, sub(ESM::fourCC("EDID"), std::string("TestToken") + '\0')
            + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(1.f)))
        + chest(0xb50, "StolenGoods") + chest(0xb51, "OrdinaryChest");
}

TEST(OblivionOwnership, ScriptHidesQuestItemsFromPlayerInventoryAndPreservesStacks)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownedChestRecords(), 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
    fixture.mEnvironment.setMechanicsManager(mechanics);
    auto& host = *MWWorld::scriptHost(world);
    const auto player = world.getPlayerPtr();
    const auto item = key(0xb52);
    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, item, 3), 3);
    ASSERT_TRUE(MWWorld::Game::setQuestItem(world, item, true));
    MWGui::InventoryItemModel model(player);
    model.update();
    ASSERT_EQ(model.getItemCount(), 1u);

    host.call("SetShowQuestItems", {}, {std::int64_t{1}}, {}, {});
    model.update();
    EXPECT_EQ(model.getItemCount(), 0u);
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto bytes = saved.serializeBinary();
    const auto restored = ESM4::RuntimeState::deserializeBinary(bytes);
    EXPECT_TRUE(restored.mHidePlayerQuestItems);
    ASSERT_EQ(restored.mPlayer.mInventory.size(), 1u);
    EXPECT_EQ(restored.mPlayer.mInventory.front().mBase, item);
    EXPECT_EQ(restored.mPlayer.mInventory.front().mCount, 3);

    auto invalid = bytes;
    invalid.back() = 2;
    EXPECT_THROW(ESM4::RuntimeState::deserializeBinary(invalid), std::runtime_error);

    host.call("SetShowQuestItems", {}, {std::int64_t{0}}, {}, {});
    model.update();
    ASSERT_EQ(model.getItemCount(), 1u);
    EXPECT_EQ(model.getItem(0).mCount, 3u);
    EXPECT_FALSE(MWWorld::Game::captureRuntimeState(world).mHidePlayerQuestItems);
}

TEST(OblivionOwnership, HorseUsesItsOwnClaimEvenInAnOwnedCell)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    MWClass::ESM4Creature::registerSelf();
    auto& host = *MWWorld::scriptHost(world);
    host.call("SetCellOwnership", {}, {ref(0xb00), ref(0xb03)}, {}, {});
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    ASSERT_FALSE(MWWorld::oblivionActorHasCellOwnershipClaim(world, world.getPlayerPtr(), room));
    ESM4::Creature base{};
    base.mId = *resolver.toFormId(key(0xb61));
    base.mFormKey = key(0xb61);
    base.mData.creatureType = 4;
    ESM4::ActorCreature placed{};
    placed.mId = *resolver.toFormId(key(0xb62));
    placed.mFormKey = key(0xb62);
    placed.mBaseObj = base.mId;
    placed.mBaseKey = base.mFormKey;
    MWWorld::LiveCellRef<ESM4::Creature> live(placed, &base);
    const MWWorld::Ptr horse(&live, &room);
    EXPECT_FALSE(MWWorld::oblivionTakingIsTheft(world, horse));
    horse.getCellRef().setOwner(ESM::RefId(*resolver.toFormId(key(0x800))));
    EXPECT_FALSE(MWWorld::oblivionTakingIsTheft(world, horse));
    MWWorld::recordOblivionHorseTheft(world, horse);
    horse.getCellRef().setOwner(ESM::RefId(*resolver.toFormId(key(0xb03))));
    EXPECT_TRUE(MWWorld::oblivionTakingIsTheft(world, horse));
    EXPECT_EQ(host.playerMiscStat(ESM4::MiscStat::HorsesStolen), 0u);
    MWWorld::recordOblivionHorseTheft(world, horse);
    EXPECT_EQ(host.playerMiscStat(ESM4::MiscStat::HorsesStolen), 1u);
    EXPECT_EQ(host.playerMiscStat(ESM4::MiscStat::Thefts), 0u);
}

TEST(OblivionOwnership, PermissionGlobalCanBeReferencedWithoutAnEditorId)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownedChestRecords(), 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    const auto chest = room.getPtr(ESM::RefId(*resolver.toFormId(key(0xb51))));
    ASSERT_FALSE(chest.isEmpty());
    const auto faction = chest.getCellRef().getOwner();
    ESM4::Npc owner{};
    owner.mFormKey = key(0xb72);
    owner.mId = *resolver.toFormId(owner.mFormKey);
    world.getStore().getWritable<ESM4::Npc>().insertStatic(owner, owner.mFormKey);
    for (const unsigned allowed : { 0u, 1u })
    {
        const auto permission = key(0xb70 + allowed);
        ESM4::GlobalVariable global{};
        global.mId = *resolver.toFormId(permission);
        global.mType = 'f';
        global.mValue = allowed;
        world.getStore().getWritable<ESM4::GlobalVariable>().insertStatic(global, permission);
        chest.getCellRef().setOwner(ESM::RefId(owner.mId));
        chest.getCellRef().setNativeOwnershipGlobal(ESM::RefId(global.mId));
        EXPECT_EQ(MWWorld::oblivionTakingIsTheft(world, chest), !allowed);
        EXPECT_EQ(MWWorld::oblivionItemIsStolen(world, chest), !allowed);
        chest.getCellRef().setOwner(faction);
        EXPECT_TRUE(MWWorld::oblivionTakingIsTheft(world, chest));
        EXPECT_TRUE(MWWorld::oblivionItemIsStolen(world, chest));
    }
}

TEST(OblivionOwnership, CountOnlyCompletedContainerTransfersAndKeepLegitimateGoodsSeparate)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool containsMode(MWGui::GuiMode mode) const override { return mode == MWGui::GM_Container; }
    } windows;
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownedChestRecords(), 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    const auto chest = room.getPtr(ESM::RefId(*resolver.toFormId(key(0xb51))));
    ASSERT_FALSE(chest.isEmpty());
    MWWorld::Game::prepareContainerInventory(world, chest);
    auto* saved = MWWorld::Game::findSavedReference(world, chest.getCellRef().getFormKey());
    ASSERT_NE(saved, nullptr);
    saved->mOwnershipRank = 2;
    ESM4::RuntimeInventoryItem item;
    item.mBase = key(0xb52);
    item.mCount = 3;
    saved->mInventory.push_back(item);
    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, item.mBase, 1), 1);
    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
    fixture.mEnvironment.setMechanicsManager(mechanics);
    fixture.mEnvironment.setWindowManager(windows);
    MWGui::ContainerItemModel from(chest);
    MWGui::InventoryItemModel to(world.getPlayerPtr());
    auto& scripts = *MWWorld::scriptHost(world);
    from.update();
    ASSERT_EQ(from.getItemCount(), 1u);
    EXPECT_TRUE(MWWorld::oblivionTakingIsTheft(world, chest));
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Thefts), 0u);
    unsigned transfers = 0;
    for (const auto amount : {2u, 1u})
    {
        auto received = from.moveItem(from.getItem(0), amount, &to, false);
        ASSERT_FALSE(received.isEmpty());
        EXPECT_EQ(received.getCellRef().getNativeOwnershipRank(), 2);
        EXPECT_TRUE(MWWorld::oblivionItemIsStolen(world, received));
        ++transfers;
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Thefts), transfers);
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::PocketsPicked), 0u);
        from.update();
    }
    EXPECT_EQ(from.getItemCount(), 0u);
    const auto carried = MWWorld::Game::captureInventory(world, world.getPlayerPtr());
    ASSERT_EQ(carried.size(), 2u);
    for (const auto& entry : carried)
        EXPECT_EQ(entry.mCount, entry.mOwner.isNull() ? 1 : 3);
}

TEST(OblivionOwnership, EvidenceKeepsLegalAndStolenStacksSeparateWhenFirstAccessedAfterLoad)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownedChestRecords(), 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    for (const bool evidence : { true, false })
    {
        const auto ptr = room.getPtr(ESM::RefId(*resolver.toFormId(key(evidence ? 0xb50 : 0xb51))));
        ASSERT_FALSE(ptr.isEmpty());
        MWWorld::Game::prepareContainerInventory(world, ptr);
        auto* saved = MWWorld::Game::findSavedReference(world, ptr.getCellRef().getFormKey());
        ASSERT_NE(saved, nullptr);
        ASSERT_EQ(saved->mOwner, key(0xb03));
        ASSERT_FALSE(saved->mCustomState.contains("opened"));
        ESM4::RuntimeInventoryItem item;
        item.mBase = key(0xb52);
        item.mCount = 2;
        saved->mInventory.push_back(item);
        item.mOwner = key(0x800);
        item.mCount = 1;
        saved->mInventory.push_back(item);
        ptr.getClass().getContainerStore(ptr);
        const auto loaded = MWWorld::Game::captureInventory(world, ptr);
        ASSERT_EQ(loaded.size(), 2u);
        for (const auto& stack : loaded)
        {
            if (stack.mCount == 2)
                EXPECT_EQ(stack.mOwner, evidence ? ESM::FormKey{} : key(0xb03));
            else
                EXPECT_EQ(stack.mOwner, key(0x800));
        }
    }
}

TEST(OblivionOwnership, MerchantsTradeCraftedGoodsByCategoryAndRetainTheirGeneratedIdentity)
{
    MWClass::OblivionNpc::registerSelf();
    MWClass::Potion::registerSelf();
    MWClass::Weapon::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(false);
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    ESM4::ActorCharacter placed{};
    placed.mId = *resolver.toFormId(key(0xa00));
    placed.mFormKey = key(0xa00);
    auto base = *store.search<ESM4::Npc>(key(0x800));
    placed.mBaseObj = base.mId;
    placed.mBaseKey = key(0x800);
    MWWorld::LiveCellRef<ESM4::Npc> npc(placed, &base);
    const MWWorld::Ptr merchant(&npc, nullptr);

    const auto check = [&](const ESM::RefId& id, int category) {
        MWWorld::ManualRef item(store, id);
        if (category == ESM::NPC::MagicItems)
        {
            item.getPtr().getCellRef().setNativeItemCondition(12.5f);
            item.getPtr().getCellRef().setEnchantmentCharge(37.f);
        }
        base.mAIData.aiFlags = ESM::NPC::Books;
        EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item.getPtr(), false));
        base.mAIData.aiFlags = category;
        EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, item.getPtr(), false));
        auto captured = MWWorld::OblivionInventory::captureStack(store, resolver, item.getPtr());
        ASSERT_TRUE(captured);
        captured->mOwner = base.mFormKey;
        auto stock = MWWorld::OblivionProfileServices::prepareActorInventory(store, resolver, {*captured});
        const auto offer = stock.front().mReference.getPtr();
        EXPECT_EQ(offer.getCellRef().getRefId(), id);
        if (category == ESM::NPC::MagicItems)
        {
            EXPECT_FLOAT_EQ(offer.getCellRef().getItemCondition(50), 12.5f);
            EXPECT_FLOAT_EQ(offer.getCellRef().getEnchantmentCharge(), 37.f);
        }
        EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, offer, true));
    };
    ESM::Potion potion{};
    potion.blank();
    for (auto flags : { ESM::Potion::OblivionMixture, ESM::Potion::OblivionPoison })
    {
        potion.mData.mFlags = flags;
        check(store.insert(potion)->mId, ESM::NPC::Potions);
    }
    potion.mData.mFlags = 0;
    MWWorld::ManualRef unrelated(store, store.insert(potion)->mId);
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, unrelated.getPtr(), false));

    ESM4::Weapon source{};
    source.mId = *resolver.toFormId(key(0xb52));
    source.mData.health = 50;
    store.getWritable<ESM4::Weapon>().insertStatic(source, key(0xb52));
    ESM::Enchantment enchantment{};
    enchantment.mSourceItem = ESM::RefId(source.mId);
    enchantment.mData = { ESM::Enchantment::WhenStrikes, 4, 150, 0 };
    const ESM4::SpellEffect fire{ ESM::fourCC("FIDG"), 3, 0, 1, ESM4::SpellEffect::Touch, 8, {} };
    enchantment.mEffects = ESM4::storeCraftedEffects(std::span(&fire, 1));
    ESM::Weapon weapon{};
    weapon.blank();
    weapon.mData.mType = ESM::Weapon::ShortBladeOneHand;
    weapon.mData.mHealth = 50;
    weapon.mEnchant = store.insert(enchantment)->mId;
    const auto enchanted = store.insert(weapon)->mId;
    check(enchanted, ESM::NPC::MagicItems);
    source.mScriptId = *resolver.toFormId(key(0xb60));
    store.getWritable<ESM4::Weapon>().insertStatic(source, key(0xb52));
    MWWorld::ManualRef scripted(store, enchanted);
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, scripted.getPtr(), false));
}

TEST(OblivionOwnership, NativeMiscMerchantsOfferProjectedRepairHammers)
{
    MWClass::Repair::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    const auto records = packageDoorRecords(0x800)
        + record(ESM4::REC_MISC, 0xb52, sub(ESM::fourCC("EDID"), std::string("RepairHammer\0", 13))
            + sub(ESM::fourCC("DATA"), bytes(10u) + bytes(1.f)));
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, records, 16);
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto base = *store.search<ESM4::Npc>(key(0x800));
    ESM4::ActorCharacter placed{};
    placed.mId = *resolver.toFormId(key(0xa00));
    placed.mFormKey = key(0xa00);
    placed.mBaseObj = base.mId;
    placed.mBaseKey = base.mFormKey;
    MWWorld::LiveCellRef<ESM4::Npc> npc(placed, &base);
    const MWWorld::Ptr merchant(&npc);
    ESM4::RuntimeInventoryItem hammer;
    hammer.mBase = key(0xb52);
    hammer.mCount = 20;
    hammer.mOwner = base.mFormKey;
    auto stock = MWWorld::OblivionProfileServices::prepareActorInventory(store, resolver, {hammer});
    ASSERT_EQ(stock.size(), 1u);
    const auto item = stock.front().mReference.getPtr();
    EXPECT_EQ(item.getType(), ESM::REC_REPA);
    base.mAIData.aiFlags = ESM::NPC::Weapon | ESM::NPC::Repair;
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item, true));
    base.mAIData.aiFlags |= ESM::NPC::Misc;
    EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, item, true));
}

TEST(OblivionOwnership, OnlyCarriedRestockingGoodsAreOfferedAndPartialRemovalRetainsSign)
{
    MWClass::OblivionNpc::registerSelf();
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownedChestRecords(), 16);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& store = world.getStore();
    auto base = *store.search<ESM4::Npc>(key(0x800));
    base.mAIData.aiFlags = ESM::NPC::Misc;
    ESM4::ActorCharacter placed{};
    placed.mId = *resolver.toFormId(key(0xa00));
    placed.mFormKey = key(0xa00);
    placed.mBaseObj = base.mId;
    placed.mBaseKey = base.mFormKey;
    MWWorld::LiveCellRef<ESM4::Npc> npc(placed, &base);
    const MWWorld::Ptr merchant(&npc, nullptr);
    merchant.getRefData().setCustomData(std::make_unique<MWClass::OblivionNpcCustomData>());
    auto& goods = merchant.getClass().getInventoryStore(merchant);
    goods.setPtr(merchant);
    ESM4::RuntimeInventoryItem stock;
    stock.mBase = key(0xb52);
    stock.mCount = 2;
    stock.mNegativeCount = true;
    auto items = MWWorld::OblivionProfileServices::stageActorInventory(
        MWWorld::OblivionProfileServices::prepareActorInventory(store, resolver, {stock}));
    goods.swapPreparedContents(*items);
    ASSERT_NE(goods.begin(), goods.end());
    const auto item = *goods.begin();
    EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, item, true));
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item, false));
    auto debit = goods.prepareItemRemoval(item, 1);
    ASSERT_TRUE(debit->commit());
    EXPECT_EQ(item.getCellRef().getCount(false), -1);
    item.getCellRef().setCount(1);
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item, true));
}

TEST(OblivionOwnership, MerchantStockInANewlyVisitedCellDoesNotRequireChestActivation)
{
    const auto placement = record(ESM4::REC_REFR, 0xb53, sub(ESM::fourCC("NAME"), bytes(0xb50u))
        + sub(ESM::fourCC("XOWN"), bytes(0x800u))
        + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})));
    const auto extra = record(ESM4::REC_REFR, 0xb54, sub(ESM::fourCC("NAME"), bytes(0xb55u))
        + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})));
    const auto ownedChest = [&](unsigned reference, unsigned container) {
        return record(ESM4::REC_REFR, reference, sub(ESM::fourCC("NAME"), bytes(container))
            + sub(ESM::fourCC("XOWN"), bytes(0x800u))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})), ESM4::Rec_Persistent);
    };
    const auto records = packageDoorRecords(0x800, false, {}, placement + extra
            + ownedChest(0xb56, 0xb57) + ownedChest(0xb58, 0xb59))
        + record(ESM4::REC_CONT, 0xb55, sub(ESM::fourCC("EDID"), std::string("ExtraStock") + '\0')
            + sub(ESM::fourCC("DATA"), std::string(1, '\0') + bytes(0.f)))
        + record(ESM4::REC_CONT, 0xb57, sub(ESM::fourCC("EDID"), std::string("VendorSecondChest") + '\0')
            + sub(ESM::fourCC("DATA"), std::string(1, '\0') + bytes(0.f)))
        + record(ESM4::REC_CONT, 0xb59, sub(ESM::fourCC("EDID"), std::string("PersonalChest") + '\0')
            + sub(ESM::fourCC("DATA"), std::string(1, '\0') + bytes(0.f)))
        + record(ESM4::REC_MISC, 0xb52, sub(ESM::fourCC("EDID"), std::string("TestToken") + '\0')
            + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(1.f)))
        + record(ESM4::REC_CONT, 0xb50, sub(ESM::fourCC("EDID"), std::string("Stock") + '\0')
            + sub(ESM::fourCC("CNTO"), bytes(0xb52u) + bytes(2u))
            + sub(ESM::fourCC("DATA"), std::string(1, '\0') + bytes(0.f)));
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, records, 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    ASSERT_TRUE(MWWorld::Game::setCellPublicFlag(world, key(0xb00), true));
    // A fence can offer services indoors while the linked chest belongs
    // to a cell the player has never entered.
    MWClass::OblivionNpc::registerSelf();
    const auto* base = world.getStore().search<ESM4::Npc>(key(0x800));
    ASSERT_NE(base, nullptr);
    ESM4::ActorCharacter placed{};
    placed.mId = *resolver.toFormId(key(0xa00));
    placed.mFormKey = key(0xa00);
    placed.mBaseObj = base->mId;
    placed.mBaseKey = key(0x800);
    placed.mMerchantContainerKey = key(0xb53);
    world.getStore().getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
    MWWorld::LiveCellRef<ESM4::Npc> npc(placed, base);
    const MWWorld::Ptr merchant(&npc, nullptr);
    const auto id = *resolver.toFormId(placed.mMerchantContainerKey);
    ASSERT_TRUE(world.getWorldModel().getResidentPtr(id).isEmpty());
    const auto chest = MWWorld::Game::getMerchantContainer(world, merchant);
    ASSERT_FALSE(chest.isEmpty());
    EXPECT_EQ(chest, world.getWorldModel().getResidentPtr(id));
    auto& shop = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb10))));
    EXPECT_EQ(chest, shop.getPtr(ESM::RefId(*resolver.toFormId(key(0xb50)))));
    EXPECT_EQ(MWWorld::Game::getMerchantContainer(world, merchant), chest);
    chest.getCellRef().setOwner(ESM::RefId(*resolver.toFormId(key(0xb03))));
    EXPECT_TRUE(MWWorld::Game::getMerchantContainer(world, merchant).isEmpty());
    chest.getCellRef().setOwner(ESM::RefId(base->mId));
    const auto additional = shop.getPtr(ESM::RefId(*resolver.toFormId(key(0xb55))));
    ASSERT_FALSE(additional.isEmpty());
    // An explicit link can originally have no XOWN (e.g. an expansion vendor).
    auto second = placed;
    second.mId = *resolver.toFormId(key(0xa01));
    second.mFormKey = key(0xa01);
    second.mMerchantContainerKey = key(0xb54);
    world.getStore().getWritable<ESM4::ActorCharacter>().insertStatic(second, second.mFormKey);
    MWWorld::LiveCellRef<ESM4::Npc> other(second, base);
    const MWWorld::Ptr peer(&other, nullptr);
    EXPECT_EQ(MWWorld::Game::getMerchantContainer(world, peer), additional);
    chest.getCellRef().setOwner({});
    EXPECT_TRUE(MWWorld::Game::getMerchantContainer(world, merchant).isEmpty());
    chest.getCellRef().setOwner(ESM::RefId(base->mId));
    const auto sources = [&] {
        std::vector<MWWorld::Ptr> result;
        world.getContainersOwnedBy(merchant, result);
        return result;
    };
    const auto vendorChest = shop.getPtr(ESM::RefId(*resolver.toFormId(key(0xb57))));
    ASSERT_FALSE(vendorChest.isEmpty());
    EXPECT_EQ(sources(), (std::vector{chest, vendorChest}));
    additional.getRefData().disable();
    additional.getCellRef().setOwner(ESM::RefId(base->mId));
    EXPECT_EQ(sources(), (std::vector{chest, vendorChest}));
    additional.getRefData().enable();
    const auto allSources = sources();
    ASSERT_EQ(allSources.size(), 3u);
    EXPECT_EQ(allSources.front(), chest);
    EXPECT_EQ(std::ranges::count(allSources, additional), 1);
    EXPECT_EQ(std::ranges::count(allSources, vendorChest), 1);
    additional.getCellRef().setOwner(ESM::RefId(*resolver.toFormId(key(0xb03))));
    EXPECT_EQ(sources(), (std::vector{chest, vendorChest}));
    vendorChest.getCellRef().setOwner({});
    EXPECT_EQ(sources(), std::vector{chest});
    ASSERT_EQ(MWWorld::Game::findSavedReference(world, key(0xb53)), nullptr);

    const auto token = ESM::RefId(*resolver.toFormId(key(0xb52)));
    auto& stock = chest.getClass().getContainerStore(chest);
    EXPECT_EQ(stock.count(token), 2);
    auto* saved = MWWorld::Game::findSavedReference(world, key(0xb53));
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->mCell, key(0xb10));
    ASSERT_EQ(saved->mInventory.size(), 1);
    EXPECT_EQ(saved->mInventory.front().mOwner, key(0x800));
    EXPECT_FALSE(saved->mCustomState.contains("opened"));
    stock.clear();
    const auto state = MWWorld::Game::captureRuntimeState(world);
    const auto entry = std::ranges::find(state.mReferences, key(0xb53), &ESM4::RuntimeReferenceState::mKey);
    ASSERT_NE(entry, state.mReferences.end());
    EXPECT_TRUE(entry->mInventory.empty());

    saved->mBase = key(0xb52);
    EXPECT_THROW(MWWorld::Game::prepareContainerInventory(world, chest), std::invalid_argument);
}

TEST(OblivionOwnership, ScriptedInteriorResetRestocksOnlyRespawningContainersOnLoad)
{
    const auto container = [](unsigned id, const char* name, char flags) {
        return record(ESM4::REC_CONT, id,
            sub(ESM::fourCC("EDID"), std::string(name) + '\0')
            + sub(ESM::fourCC("CNTO"), bytes(0xb52u) + bytes(2u))
            + sub(ESM::fourCC("DATA"), std::string(1, flags) + bytes(0.f)));
    };
    const auto placed = [](unsigned id, unsigned base) {
        return record(ESM4::REC_REFR, id, sub(ESM::fourCC("NAME"), bytes(base))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})));
    };
    const auto records = packageDoorRecords(0x800, false, placed(0xb53, 0xb50) + placed(0xb54, 0xb51))
        + record(ESM4::REC_MISC, 0xb52, sub(ESM::fourCC("EDID"), std::string("TestToken") + '\0')
            + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(1.f)))
        + container(0xb50, "RespawningUrn", 2) + container(0xb51, "OrdinaryUrn", 0);
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, records, 16);
    auto& world = fixture.mWorld;
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xb00))));
    MWWorld::Ptr respawning, ordinary;
    room.forEach([&](const MWWorld::Ptr& ptr) {
        if (ptr.getCellRef().getFormKey() == key(0xb53)) respawning = ptr;
        if (ptr.getCellRef().getFormKey() == key(0xb54)) ordinary = ptr;
        return true;
    });
    ASSERT_FALSE(respawning.isEmpty());
    ASSERT_FALSE(ordinary.isEmpty());
    const auto token = ESM::RefId(*resolver.toFormId(key(0xb52)));
    for (const auto& ptr : {respawning, ordinary})
    {
        auto& inventory = ptr.getClass().getContainerStore(ptr);
        ASSERT_EQ(inventory.count(token), 2);
        inventory.clear();
    }

    auto& host = *MWWorld::scriptHost(world);
    host.call("ResetInterior", {}, {ref(0xb00)}, {}, {});
    EXPECT_EQ(respawning.getClass().getContainerStore(respawning).count(token), 0);
    const auto queued = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    EXPECT_EQ(queued.mPendingInteriorResets, std::set{key(0xb00)});
    EXPECT_THROW(host.call("ResetInterior", {}, {ref(0xb52)}, {}, {}), ObScript::RuntimeError);

    MWWorld::Game::applyInteriorReset(world, room);
    EXPECT_EQ(respawning.getClass().getContainerStore(respawning).count(token), 2);
    EXPECT_EQ(ordinary.getClass().getContainerStore(ordinary).count(token), 0);
    EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mPendingInteriorResets.empty());
    respawning.getClass().getContainerStore(respawning).clear();
    MWWorld::Game::applyInteriorReset(world, room);
    EXPECT_EQ(respawning.getClass().getContainerStore(respawning).count(token), 0);

    const MWWorld::GlobalVariableName days(std::string_view("GameDaysPassed"));
    world.setGlobalInt(days, 10);
    room.setOblivionInteriorDeparture(world.getTimeStamp());
    ESM::CellState detached{};
    room.saveState(detached);
    ASSERT_TRUE(detached.mOblivionInteriorDeparture.has_value());
    room.setOblivionInteriorDeparture(std::nullopt);
    room.loadState(detached);
    world.setGlobalInt(days, 13);
    MWWorld::Game::applyInteriorReset(world, room);
    EXPECT_EQ(respawning.getClass().getContainerStore(respawning).count(token), 0);
    EXPECT_FALSE(room.getOblivionInteriorDeparture().has_value());

    room.loadState(detached);
    world.setGlobalInt(days, 14);
    MWWorld::Game::applyInteriorReset(world, room);
    EXPECT_EQ(respawning.getClass().getContainerStore(respawning).count(token), 2);
    EXPECT_EQ(ordinary.getClass().getContainerStore(ordinary).count(token), 0);
    EXPECT_FALSE(room.getOblivionInteriorDeparture().has_value());
}

TEST(OblivionOwnership, ScriptedRaceQueryUsesPlayerRaceAndRejectsNonActors)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, packageDoorRecords(0x800), 12);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    auto& host = *MWWorld::scriptHost(world);
    const ObScript::ReferenceValue player{ESM::FormKey::dynamic("player", 1), {}};
    EXPECT_EQ(ObScript::asInteger(host.call("IsActor", player, {}, {}, {})), 1);
    EXPECT_EQ(ObScript::asInteger(host.call("IsActor", ref(0xb02), {}, {}, {})), 0);
    EXPECT_EQ(ObScript::asInteger(host.call("IsActor", ref(0xffff), {}, {}, {})), 0);
    EXPECT_EQ(ObScript::asInteger(host.call("GetIsRace", player, {ref(0xb04)}, {}, {})), 1);
    EXPECT_EQ(ObScript::asInteger(host.call("GetIsRace", player, {ref(0xb03)}, {}, {})), 0);
    EXPECT_EQ(ObScript::asInteger(host.call("GetIsRace", ref(0xb02), {ref(0xb04)}, {}, {})), 0);
    EXPECT_EQ(ObScript::asInteger(host.call("GetPCIsRace", ref(0xb02), {ref(0xb04)}, {}, {})), 1);
    EXPECT_EQ(ObScript::asInteger(host.call("GetPCIsRace", {}, {ref(0xb03)}, {}, {})), 0);
    EXPECT_EQ(ObScript::asInteger(host.call("GetPCIsRace", {}, {}, {}, {})), 0);

    auto& ai = *MWMechanics::packageService(world);
    ESM4::PackageCondition condition{};
    condition.mFunction = ESM4::FUN_GetPCIsRace;
    condition.mComparisonValue = 1;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mParameter1.mIsFormId = true;
    condition.mParameter1.mReferenceKey = key(0xb04);
    const auto speaker = world.getPlayerPtr();
    EXPECT_EQ(ai.evaluateDialogueConditions(speaker, {}, std::span{&condition, 1}), ESM4::ConditionResult::True);
    condition.mParameter1.mReferenceKey = key(0xb03);
    EXPECT_EQ(ai.evaluateDialogueConditions(speaker, {}, std::span{&condition, 1}), ESM4::ConditionResult::False);
}

TEST(OblivionOwnership, PackageArrivalUsesAiCellAndChangesOnlyOwnedBoundaryLocks)
{
    for (const bool shifted : {false, true})
    for (const bool warm : {false, true})
    for (const auto [owner, rank, owns] : std::array{
        std::tuple{0x800u, 0, true}, std::tuple{0xb03u, 0, true},
        std::tuple{0xb03u, -1, false}, std::tuple{7u, 0, false}})
    {
        SCOPED_TRACE(shifted);
        SCOPED_TRACE(warm);
        SCOPED_TRACE(owner);
        SCOPED_TRACE(rank);
        TestingOpenMW::NativeWorldFixture fixture(shifted, false, false, {}, {},
            packageDoorRecords(owner), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        installDoorPackage(world);
        auto native = *world.getStore().search<ESM4::Npc>(key(0x800));
        native.mFactions.push_back({ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb03))->toUint32(),
            static_cast<std::int8_t>(rank), 0, 0, 0});
        world.getStore().getWritable<ESM4::Npc>().insertStatic(native, native.mFormKey);
        if (warm) { EXPECT_TRUE(boundaryDoor(world).getCellRef().isLocked()); }
        auto& ai = *MWMechanics::packageService(world);
        const auto& shop = *world.getStore().search<ESM4::Cell>(key(0xb00));
        ASSERT_FALSE(MWWorld::Game::getCellFlags(world, shop) & ESM4::CELL_HandChgd);
        const auto before = MWWorld::Game::captureRuntimeState(world);
        ai.restore(packageArrivalState(world));
        ai.updateUnloaded(.25f);
        const auto flags = MWWorld::Game::getCellFlags(world, shop);
        EXPECT_EQ(bool(flags & ESM4::CELL_HandChgd), owns);
        EXPECT_FALSE(flags & ESM4::CELL_Public);
        EXPECT_EQ(MWWorld::Game::getCellOwner(world, shop), shop.mOwner);
        EXPECT_FALSE(ai.admitsVisitors(key(0xb21)));
        EXPECT_TRUE(world.getWorldModel().getPtr(
            *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb20))).isEmpty());
        if (owns && !warm)
        {
            const auto pending = MWWorld::Game::captureRuntimeState(world);
            const auto it = std::find_if(pending.mReferences.begin(), pending.mReferences.end(),
                [&](const auto& reference) { return reference.mKey == key(0xb12); });
            ASSERT_NE(it, pending.mReferences.end());
            EXPECT_TRUE(std::get<bool>(it->mCustomState.at("native.package.lock_projection_pending")));
            EXPECT_EQ(ESM4::RuntimeState::deserializeBinary(pending.serializeBinary()).mReferences,
                pending.mReferences);
        }
        ASSERT_TRUE(ai.state(key(0xb20)));
        EXPECT_EQ(ai.state(key(0xb20))->mCell, key(0xb00));
        EXPECT_EQ(ai.state(key(0xb20))->mPhase, ESM4::PackagePhase::Wait);
        const auto door = boundaryDoor(world);
        EXPECT_EQ(door.getCellRef().isLocked(), !owns);
        EXPECT_EQ(door.getCellRef().getLockLevel(), owns ? -30 : 30);
        auto after = MWWorld::Game::captureRuntimeState(world);
        EXPECT_EQ(after.mNativeCrime, before.mNativeCrime);
        EXPECT_EQ(after.mPlayer.mInventory, before.mPlayer.mInventory);
        // The inner side has no authored lock. A physical prison-style lock
        // and another room's teleport lock must not be created/changed.
        for (const auto [id, level] : {std::pair{0xb02u, 0}, {0xb33u, 90}, {0xb35u, 60}})
        {
            const auto it = std::find_if(after.mReferences.begin(), after.mReferences.end(),
                [&](const auto& reference) { return reference.mKey == key(id); });
            ASSERT_NE(it, after.mReferences.end());
            EXPECT_EQ(it->mLockLevel, level);
        }
    }
}

TEST(OblivionOwnership, UnloadedWanderResumesItsRouteAfterGreetingThePlayer)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world, 0);
    boundaryDoor(world).getCellRef().unlock();

    ESM4::Pathgrid source{};
    source.mFormKey = key(0xb41);
    source.mData = 1;
    source.mNodes = {{0, 0, 0, 0, 0, 0}};
    ESM4::Pathgrid destination{};
    destination.mFormKey = key(0xb42);
    destination.mData = 2;
    destination.mNodes = {{0, 0, 0, 1, 0, 0}, {512, 0, 0, 1, 0, 0}};
    destination.mLinks = {{0, 1}, {1, 0}};
    auto& paths = MWWorld::gamePathgrids(world.getStore());
    paths.registerPathgrid(source, key(0xb10));
    paths.registerPathgrid(destination, key(0xb00));

    auto state = packageArrivalState(world);
    auto& actor = state.mActorAi.front();
    actor.mCell = actor.mLastValidCell = key(0xb10);
    actor.mDestinationPosition.pos[0] = 512;
    actor.mPhase = ESM4::PackagePhase::ReadyForDialogue;
    actor.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;
    actor.mTarget = state.mPlayer.mReference;
    auto& ai = *MWMechanics::packageService(world);
    ai.restore(ESM4::RuntimeState::deserializeBinary(state.serializeBinary()));
    ASSERT_NE(ai.state(actor.mActor), nullptr);
    const auto actorRef = ObScript::ReferenceValue{actor.mActor, {}};
    auto& host = *MWWorld::scriptHost(world);
    EXPECT_EQ(ObScript::asInteger(host.call("GetCurrentAIPackage", actorRef, {}, {}, {})), 13);

    for (int i = 0; i < 16 && ai.state(actor.mActor)->mCell != actor.mDestinationCell; ++i)
        ai.updateUnloaded(.25f);
    const auto* resumed = ai.state(actor.mActor);
    ASSERT_NE(resumed, nullptr);
    EXPECT_EQ(resumed->mCell, actor.mDestinationCell);
    EXPECT_EQ(resumed->mLastTransitionDoor, key(0xb12));
    EXPECT_EQ(resumed->mPackage, actor.mPackage);
    EXPECT_EQ(resumed->mBoundary, ESM4::PhaseBoundary::None);
    EXPECT_TRUE(resumed->mTarget.isNull());
}

TEST(OblivionOwnership, CurrentLocationWanderDropsOldCellRouteAndHoldsAtZeroRadius)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world, 0);
    auto wander = *world.getStore().search<ESM4::AIPackage>(key(0xb40));
    wander.mLocationData.mKind = ESM4::PackageLocationKind::CurrentLocation;
    wander.mLocationData.mRadius = 0;
    world.getStore().getWritable<ESM4::AIPackage>().insertStatic(wander, wander.mFormKey);

    ESM4::Pathgrid pathgrid{};
    pathgrid.mFormKey = key(0xb42);
    pathgrid.mData = 1;
    pathgrid.mNodes = {{512, 0, 0, 0, 0, 0}};
    MWWorld::gamePathgrids(world.getStore()).registerPathgrid(pathgrid, key(0xb10));

    auto saved = packageArrivalState(world);
    auto& actor = saved.mActorAi.front();
    actor.mCell = actor.mLastValidCell = key(0xb10);
    actor.mPhase = ESM4::PackagePhase::Wait;
    auto& ai = *MWMechanics::packageService(world);
    ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
    const auto* placed = ai.state(actor.mActor);
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->mPhase, ESM4::PackagePhase::Resolve);
    EXPECT_FALSE(placed->mHasDestination);
    for (int step = 0; step < 8 && !ai.state(actor.mActor)->mHasDestination; ++step)
        ai.updateUnloaded(.25f);
    const auto* holding = ai.state(actor.mActor);
    ASSERT_NE(holding, nullptr);
    ASSERT_TRUE(holding->mHasDestination);
    EXPECT_EQ(holding->mDestinationCell, actor.mCell);
    EXPECT_EQ(holding->mDestinationPosition.asVec3(), actor.mLastValidPosition.asVec3());
}

TEST(OblivionOwnership, PackageDoorEndRelocksOnceAndRestoredWaitDoesNotReplayArrival)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world);
    auto& ai = *MWMechanics::packageService(world);
    ai.restore(packageArrivalState(world));
    ai.updateUnloaded(.25f);
    const auto door = boundaryDoor(world);
    ASSERT_FALSE(door.getCellRef().isLocked());
    EXPECT_TRUE(ai.admitsVisitors(key(0xb00)));
    auto saved = MWWorld::Game::captureRuntimeState(world);
    ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
    EXPECT_TRUE(ai.admitsVisitors(key(0xb00)));
    // A manual/script lock after arrival must survive restoration of the
    // already-waiting package. Arrival is an event, not a per-frame repair.
    door.getCellRef().lock(45);
    ai.updateUnloaded(.25f);
    EXPECT_TRUE(door.getCellRef().isLocked());
    EXPECT_FALSE(ai.admitsVisitors(key(0xb00)));
    EXPECT_EQ(door.getCellRef().getLockLevel(), 45);
    door.getCellRef().unlock();
    auto ended = MWWorld::Game::captureRuntimeState(world);
    auto& actor = *std::find_if(ended.mActorAi.begin(), ended.mActorAi.end(),
        [&](const auto& value) { return value.mActor == key(0xb20); });
    actor.mDurationRemaining = 0;
    ai.restore(ended);
    ai.updateUnloaded(.25f);
    EXPECT_TRUE(door.getCellRef().isLocked());
    EXPECT_EQ(door.getCellRef().getLockLevel(), 45);
    EXPECT_EQ(ai.state(key(0xb20))->mPhase, ESM4::PackagePhase::Complete);
    EXPECT_FALSE(ai.admitsVisitors(key(0xb00)));
    door.getCellRef().unlock();
    ai.updateUnloaded(.25f); // No next package: ending must not be replayed.
    EXPECT_FALSE(door.getCellRef().isLocked());
    EXPECT_FALSE(ai.admitsVisitors(key(0xb00)));
}

TEST(OblivionOwnership, ScriptAndConsoleDoorActionsAffectTrespassWithoutChangingCellOwnership)
{
    for (bool shifted : { false, true })
    {
        SCOPED_TRACE(shifted);
        TestingOpenMW::NativeWorldFixture fixture(shifted, false, false, {}, {}, packageDoorRecords(0xb03), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        auto& host = *MWWorld::scriptHost(world);
        const auto run = Oblivion::consoleRules().mExecute;
        const auto door = boundaryDoor(world);
        const auto player = world.getPlayerPtr();
        const auto& shop = *world.getStore().search<ESM4::Cell>(key(0xb00));
        ASSERT_TRUE(door.getCellRef().isLocked());
        EXPECT_EQ(run("player.IsTrespassing", {}), "IsTrespassing >> 1.00");
        EXPECT_EQ(run("GetTrespassWarningLevel", player), "GetTrespassWarningLevel >> -1.00");
        EXPECT_EQ(run("Unlock", door), "");
        EXPECT_EQ(run("GetLocked", door), "GetLocked >> 0.00");
        EXPECT_EQ(run("IsTrespassing", player), "IsTrespassing >> 0.00");
        EXPECT_EQ(run("Lock 45", door), "");
        EXPECT_EQ(door.getCellRef().getLockLevel(), 45);
        EXPECT_EQ(run("IsTrespassing", player), "IsTrespassing >> 1.00");
        host.call("Unlock", ref(0xb12), {}, {}, {});
        EXPECT_EQ(run("IsTrespassing", player), "IsTrespassing >> 0.00");
        EXPECT_EQ(run("Lock", door), "");
        EXPECT_EQ(door.getCellRef().getLockLevel(), 30);
        EXPECT_EQ(run("IsTrespassing", player), "IsTrespassing >> 1.00");
        EXPECT_EQ(MWWorld::Game::getCellOwner(world, shop), shop.mOwner);
        EXPECT_FALSE(MWWorld::Game::getCellFlags(world, shop) & ESM4::CELL_Public);
    }
}

TEST(OblivionOwnership, OpeningAnAlreadyUnlockedShopIsSeparateFromScriptedPublicAccess)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world);
    auto& ai = *MWMechanics::packageService(world);
    const auto& shop = *world.getStore().search<ESM4::Cell>(key(0xb00));
    const auto flags = [&] { return MWWorld::Game::getCellFlags(world, shop); };
    const auto door = boundaryDoor(world);
    door.getCellRef().unlock();
    ASSERT_FALSE(flags() & (ESM4::CELL_Public | ESM4::CELL_HandChgd));
    ASSERT_TRUE(MWWorld::Game::setCellPublicFlag(world, shop.mFormKey, true));
    EXPECT_TRUE(flags() & ESM4::CELL_Public);
    EXPECT_FALSE(flags() & ESM4::CELL_HandChgd);
    ai.restore(packageArrivalState(world));
    ai.updateUnloaded(.25f);
    EXPECT_TRUE(flags() & ESM4::CELL_Public);
    EXPECT_TRUE(flags() & ESM4::CELL_HandChgd);
    ASSERT_TRUE(MWWorld::Game::setCellPublicFlag(world, shop.mFormKey, false));
    EXPECT_FALSE(flags() & ESM4::CELL_Public);
    EXPECT_TRUE(flags() & ESM4::CELL_HandChgd);
}

TEST(OblivionOwnership, PackageLockUsesInteriorDifficultyAndKeyForReciprocalExteriorDoor)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800, true), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world, 0xa0); // Lock at location, unlock at end.
    auto& ai = *MWMechanics::packageService(world);
    ai.restore(packageArrivalState(world));
    ai.updateUnloaded(.25f);

    const auto checkExterior = [&](const ESM4::RuntimeState& state, bool locked) {
        const auto exterior = std::ranges::find(state.mReferences, key(0xb12), &ESM4::RuntimeReferenceState::mKey);
        ASSERT_NE(exterior, state.mReferences.end());
        EXPECT_EQ(exterior->mLockLevel, locked ? 90 : -90);
        EXPECT_EQ(std::get<bool>(exterior->mCustomState.at("locked")), locked);
        EXPECT_TRUE(std::get<bool>(exterior->mCustomState.at("native.package.lock_projection_pending")));
    };
    auto state = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    checkExterior(state, true);
    const auto& store = world.getStore();
    const auto* outside = store.search<ESM4::Reference>(key(0xb12));
    ASSERT_NE(outside, nullptr);
    EXPECT_TRUE(outside->mKey.isZeroOrUnset());
    auto projected = *outside;
    projected.mIsLocked = true;
    projected.mLockLevel = 90;
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    EXPECT_EQ(MWWorld::oblivionDoorLockKey(store, projected), ESM::RefId(*resolver.toFormId(key(0xb43))));
    projected.mDoor.destDoor = *resolver.toFormId(key(0xb33));
    EXPECT_TRUE(MWWorld::oblivionDoorLockKey(store, projected).empty());
    const auto actor = std::ranges::find(state.mActorAi, key(0xb20), &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(actor, state.mActorAi.end());
    actor->mDurationRemaining = 0;
    ai.restore(state);
    ai.updateUnloaded(.25f);
    checkExterior(MWWorld::Game::captureRuntimeState(world), false);
}

namespace
{
    void reloadPackageState(MWWorld::World& world, const ESM4::RuntimeState& saved)
    {
        ESM::ESMWriter writer;
        auto stream = std::make_unique<std::stringstream>();
        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
        writer.save(*stream);
        writer.startRecord(ESM::REC_T4ST);
        saved.save(writer);
        writer.endRecord(ESM::REC_T4ST);
        ESM::ESMReader reader;
        reader.open(std::move(stream), "package-lock-restore");
        ASSERT_EQ(reader.getRecName(), ESM::REC_T4ST);
        reader.getRecHeader();
        MWWorld::Game::readState(world, reader);
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    }
}

TEST(OblivionOwnership, SaveUsesSettledPlacementOnlyForActorsThatCannotMoveOffscreen)
{
    for (bool noLowProcess : { false, true })
    {
        SCOPED_TRACE(noLowProcess);
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        installDoorPackage(world);
        auto& store = world.getStore();
        auto npc = *store.search<ESM4::Npc>(key(0x800));
        if (noLowProcess)
            npc.mBaseConfig.tes4.flags |= ESM4::Npc::TES4_NoLowLevelProc;
        else
            npc.mBaseConfig.tes4.flags &= ~ESM4::Npc::TES4_NoLowLevelProc;
        store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
        auto& ai = *MWMechanics::packageService(world);
        auto saved = packageArrivalState(world);
        const auto initial = saved.mActorAi.front().mLastValidPosition;
        ai.restore(saved);
        auto& placed = saved.mReferences.emplace_back();
        placed.mKey = key(0xb20);
        placed.mBase = key(0x800);
        placed.mCell = key(0xb00);
        placed.mPosition = initial;
        placed.mPosition.pos[2] += 5.f;
        ai.capture(saved);
        ASSERT_EQ(saved.mActorAi.size(), 1u);
        EXPECT_EQ(saved.mActorAi.front().mLastValidPosition, noLowProcess ? placed.mPosition : initial);
        EXPECT_EQ(ai.state(placed.mKey)->mLastValidPosition, initial);
        ai.restore(saved);
        EXPECT_EQ(ai.state(placed.mKey)->mLastValidPosition, saved.mActorAi.front().mLastValidPosition);
    }
}

TEST(OblivionOwnership, PreAccessSaveRestoresAnOpenShopWithoutReplayingDoorActions)
{
    for (const bool service : {false, true})
    {
        SCOPED_TRACE(service);
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800, true), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        installDoorPackage(world, service ? 0x311 : 0x310);
        auto& ai = *MWMechanics::packageService(world);
        ai.restore(packageArrivalState(world));
        ai.updateUnloaded(.25f);
        auto saved = MWWorld::Game::captureRuntimeState(world);
        const auto inside = std::ranges::find(saved.mReferences, key(0xb02), &ESM4::RuntimeReferenceState::mKey);
        ASSERT_NE(inside, saved.mReferences.end());
        ASSERT_LT(inside->mLockLevel, 0);
        ASSERT_EQ(inside->mCustomState.erase(MWMechanics::OblivionAiService::DoorAccessKey), 1u);
        ASSERT_NO_FATAL_FAILURE(reloadPackageState(world, saved));
        const auto* restored = MWMechanics::packageService(world);
        ASSERT_NE(restored, nullptr);
        EXPECT_EQ(restored->admitsVisitors(key(0xb00)), service);
        const auto* unchanged = MWWorld::Game::findSavedReference(world, key(0xb02));
        ASSERT_NE(unchanged, nullptr);
        EXPECT_FALSE(unchanged->mCustomState.contains(MWMechanics::OblivionAiService::DoorAccessKey));
        EXPECT_FALSE(restored->admitsVisitors(key(0xb21)));
        auto& room = world.getWorldModel().getCell(ESM::RefId(
            *ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xb00))));
        MWWorld::Ptr door;
        room.forEach([&](const MWWorld::Ptr& ptr) {
            if (ptr.getCellRef().getFormKey() == key(0xb02))
                door = ptr;
            return true;
        });
        ASSERT_FALSE(door.isEmpty());
        world.getWorldModel().registerPtr(door);
        door.getCellRef().lock(35);
        EXPECT_FALSE(restored->admitsVisitors(key(0xb00)));
        EXPECT_EQ(door.getCellRef().getLockLevel(), 35);
    }
}

TEST(OblivionOwnership, RestoringOnlyADoorLockLeavesRemoteCellUnloadedUntilFirstVisit)
{
    for (bool moved : { false, true })
    {
        SCOPED_TRACE(moved);
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        installDoorPackage(world);
        auto& ai = *MWMechanics::packageService(world);
        ai.restore(packageArrivalState(world));
        ai.updateUnloaded(.25f);
        auto saved = MWWorld::Game::captureRuntimeState(world);
        const auto remote = std::ranges::find(saved.mReferences, key(0xb12), &ESM4::RuntimeReferenceState::mKey);
        ASSERT_NE(remote, saved.mReferences.end());
        ASSERT_TRUE(remote->mCustomState.contains("native.package.lock_projection_pending"));
        if (moved)
            remote->mPosition.pos[2] += 15.f;
        ASSERT_NO_FATAL_FAILURE(reloadPackageState(world, saved));
        EXPECT_TRUE(MWMechanics::packageService(world)->admitsVisitors(key(0xb00)));
        if (!moved)
        {
            const auto beforeVisit = MWWorld::Game::captureRuntimeState(world);
            EXPECT_EQ(beforeVisit.mReferences, saved.mReferences);
        }
        const auto door = boundaryDoor(world);
        EXPECT_EQ(door.getRefData().getPosition(), remote->mPosition);
        EXPECT_FALSE(door.getCellRef().isLocked());
        EXPECT_EQ(door.getCellRef().getLockLevel(), -30);
        door.getCellRef().lock(55);
        world.getWorldModel().registerPtr(door);
        EXPECT_EQ(door.getCellRef().getLockLevel(), 55);
    }
}

TEST(OblivionOwnership, DeferredPackageLockSurvivesWorldRestoreAndRejectsMalformedProjectionBeforeCommit)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    installDoorPackage(world);
    auto& ai = *MWMechanics::packageService(world);
    ai.restore(packageArrivalState(world));
    ai.updateUnloaded(.25f);
    const auto unregisteredDoor = boundaryDoor(world, false);
    EXPECT_TRUE(unregisteredDoor.getCellRef().isLocked());
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto savedDoor = std::find_if(saved.mReferences.begin(), saved.mReferences.end(),
        [&](const auto& reference) { return reference.mKey == key(0xb12); });
    ASSERT_NE(savedDoor, saved.mReferences.end());
    ASSERT_TRUE(savedDoor->mCustomState.contains("native.package.lock_projection_pending"));
    EXPECT_FALSE(std::get<bool>(savedDoor->mCustomState.at("locked")));
    EXPECT_EQ(savedDoor->mLockLevel, -30);
    ASSERT_TRUE(std::get<bool>(savedDoor->mCustomState.at(MWMechanics::OblivionAiService::DoorAccessKey)));
    for (int corruption = 0; corruption < 4; ++corruption)
    {
        auto invalid = saved;
        auto& door = *std::find_if(invalid.mReferences.begin(), invalid.mReferences.end(),
            [&](const auto& reference) { return reference.mKey == key(0xb12); });
        if (corruption == 0) door.mCustomState.erase("locked");
        if (corruption == 1) door.mCustomState["native.package.lock_projection_pending"] = std::int64_t(1);
        if (corruption == 2) door.mCustomState[MWMechanics::OblivionAiService::DoorAccessKey] = std::int64_t(1);
        if (corruption == 3) door.mCustomState[MWMechanics::OblivionAiService::DoorAccessKey] = false;
        EXPECT_THROW(ai.prepareRestore(invalid), std::invalid_argument);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), saved.serializeBinary());
    }
    ASSERT_NO_FATAL_FAILURE(reloadPackageState(world, saved));
    const auto door = boundaryDoor(world);
    EXPECT_FALSE(door.getCellRef().isLocked());
    EXPECT_EQ(door.getCellRef().getLockLevel(), -30);
    auto projected = MWWorld::Game::captureRuntimeState(world);
    const auto projectedDoor = std::find_if(projected.mReferences.begin(), projected.mReferences.end(),
        [&](const auto& reference) { return reference.mKey == key(0xb12); });
    ASSERT_NE(projectedDoor, projected.mReferences.end());
    EXPECT_FALSE(projectedDoor->mCustomState.contains("native.package.lock_projection_pending"));
    door.getCellRef().lock(55);
    world.getWorldModel().registerPtr(door);
    EXPECT_EQ(door.getCellRef().getLockLevel(), 55);
    EXPECT_TRUE(door.getCellRef().isLocked()); // Registration cannot replay the old unlock.
}

TEST(OblivionOwnership, InterruptibleAmbushReevaluatesChangedConditionsAndReleasesItsDoor)
{
    for (const bool mustComplete : {false, true})
    for (const auto phase : {ESM4::PackagePhase::Wait, ESM4::PackagePhase::ReadyForM15Combat})
    {
        SCOPED_TRACE(mustComplete);
        SCOPED_TRACE(static_cast<unsigned>(phase));
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, packageDoorRecords(0x800), 11);
        auto& world = fixture.mWorld;
        setupPlayer(world);
        installDoorPackage(world);
        auto package = *world.getStore().search<ESM4::AIPackage>(key(0xb40));
        package.mPackageType = ESM4::AIPackageType::Ambush;
        package.mPackageFlags = ESM4::decodePackageFlags(0x10 | (mustComplete ? 4 : 0));
        ESM4::PackageCondition condition{};
        condition.mFunction = 68; // GetIsClass: class now matches, making Equals0 false.
        condition.mComparisonValue = 0;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mParameter1.mIsFormId = true;
        condition.mParameter1.mReferenceKey = key(0xb05);
        package.mCanonicalConditions = {condition};
        world.getStore().getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
        const auto door = boundaryDoor(world);
        door.getCellRef().unlock();
        auto state = packageArrivalState(world);
        auto& actor = state.mActorAi.front();
        actor.mPackageType = ESM4::AIPackageType::Ambush;
        actor.mProcedure = ESM4::PackageProcedure::Ambush;
        actor.mPhase = phase;
        actor.mTarget = state.mPlayer.mReference;
        actor.mTargetBase = ESM::FormKey::dynamic("player-base", 1);
        auto& ai = *MWMechanics::packageService(world);
        ai.restore(state);
        ai.updateUnloaded(.25f);
        EXPECT_EQ(ai.state(key(0xb20))->mPackage, mustComplete ? key(0xb40) : ESM::FormKey{});
        EXPECT_EQ(door.getCellRef().isLocked(), !mustComplete);
    }
}

namespace
{
    // Lifecycle guards supplement the original-content UI course. They do not
    // establish original game semantics or normal-input acceptance.
    std::string transferableItemRecords(
        const std::string& event = "OnAdd player", std::uint32_t type = ESM4::REC_INGR,
        const std::string& properties = {})
    {
        const std::array<std::uint32_t, 6> local{1, 0, 0, 0, 1, 0};
        return record(ESM4::REC_SCPT, 0xe01,
            sub(ESM::fourCC("EDID"), std::string("TransferScript\0", 15))
            + sub(ESM::fourCC("SLSD"), bytes(local))
            + sub(ESM::fourCC("SCVR"), std::string("found\0", 6))
            + sub(ESM::fourCC("SCTX"), "scn TransferScript\nshort found\nbegin " + event + "\nset found to 1\nend\n"))
            + record(type, 0xe00, sub(ESM::fourCC("EDID"), std::string("TransferIngredient\0", 19))
                + sub(ESM::fourCC("SCRI"), bytes(0xe01u)) + properties);
    }

    ESM4::RuntimeState transferableIngredientState()
    {
        ESM4::RuntimeState state;
        const auto owner = ESM::FormKey::dynamic("inventory-script", 1);
        ESM4::RuntimeInventoryItem item;
        item.mBase = key(0xe00); item.mCount = 1; item.mScriptOwner = owner;
        state.mPlayer.mInventory.push_back(item);
        ObScript::ScriptUnitId unit{key(0xe01), "headless.esm"};
        state.mScriptInstances.push_back({unit.serialize(), owner, {std::int64_t{1}}, true});
        return state;
    }
}

namespace
{
    std::string scriptedMiscRecords(const std::string& body, const std::string& base = ownershipRecords())
    {
        const std::array<std::uint32_t, 6> local{1, 0, 0, 0, 1, 0};
        return base + record(ESM4::REC_SCPT, 0xe01,
            sub(ESM::fourCC("EDID"), std::string("ItemScript") + '\0')
            + sub(ESM::fourCC("SLSD"), bytes(local))
            + sub(ESM::fourCC("SCVR"), std::string("found") + '\0')
            + sub(ESM::fourCC("SCTX"), "scn ItemScript\nshort found\n" + body))
            + record(ESM4::REC_MISC, 0xe00, sub(ESM::fourCC("EDID"), std::string("Token") + '\0')
                + sub(ESM::fourCC("SCRI"), bytes(0xe01u))
                + sub(ESM::fourCC("DATA"), bytes(73u) + bytes(1.f)));
    }
}

TEST(OblivionItemScriptTransfer, CarriedFrameOnlyScriptStartsOnceWithItsOwnLocals)
{
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {},
        scriptedMiscRecords("begin GameMode\nset found to found + 1\nend\n"), 6);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& scripts = *MWWorld::scriptHost(world);
    const auto token = *inventory.add(ESM::RefId(*resolver.toFormId(key(0xe00))), 1, false);
    ASSERT_TRUE(token.getCellRef().getNativeScriptOwner().isNull());
    scripts.update(0);
    const auto owner = token.getCellRef().getNativeScriptOwner();
    ASSERT_FALSE(owner.isNull());
    scripts.update(0);
    EXPECT_EQ(token.getCellRef().getNativeScriptOwner(), owner);
    const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    const auto found = std::ranges::find(saved.mScriptInstances, owner, &ESM4::RuntimeScriptInstance::mContext);
    ASSERT_NE(found, saved.mScriptInstances.end());
    ASSERT_EQ(found->mLocals.size(), 1u);
    EXPECT_EQ(found->mLocals.front(), ESM4::RuntimeScriptValue{std::int64_t{2}});
}

TEST(OblivionItemScriptTransfer, OnAddChangesSharedBaseValueBeforeTheNextInstruction)
{
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {},
        scriptedMiscRecords("begin OnAdd player\nSetItemValue 0\nset found to 1\nend\n"), 6);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const ESM::RefId id(*resolver.toFormId(key(0xe00)));
    auto& scripts = *MWWorld::scriptHost(world);
    const auto item = *inventory.add(id, 1, false);
    ASSERT_EQ(MWWorld::oblivionTradeValue(world, item, true), 73);
    const auto source = world.getWorldModel().getPtr(*resolver.toFormId(key(0xb02)));
    ASSERT_EQ(scripts.dispatchLootedItem(source, item), item);
    const auto details = Oblivion::Ui::itemDetails(world, item);
    ASSERT_TRUE(details);
    EXPECT_EQ(details->mValue, 0);
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, false), 0);
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, true), 0);
    EXPECT_EQ(MWWorld::oblivionBaseItemValue(world, id, 73), 0);
    EXPECT_EQ(MWWorld::oblivionBaseItemValue(world, source.getCellRef().getRefId(), 19), 19);
    EXPECT_EQ(item.getClass().getValue(item), 73);
    auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    ASSERT_EQ(saved.mItemValues.size(), 1u);
    EXPECT_EQ(saved.mItemValues.at(key(0xe00)), 0);
    const auto owner = item.getCellRef().getNativeScriptOwner();
    const auto found = std::ranges::find(saved.mScriptInstances, owner, &ESM4::RuntimeScriptInstance::mContext);
    ASSERT_NE(found, saved.mScriptInstances.end());
    ASSERT_EQ(found->mLocals.size(), 1u);
    EXPECT_EQ(found->mLocals.front(), ESM4::RuntimeScriptValue{std::int64_t{1}});
    saved.mVersion = 136;
    EXPECT_THROW(saved.serializeBinary(), std::runtime_error);
}

TEST(OblivionItemScriptTransfer, OnAddGetInCellUsesTheReceivingInventoryLocation)
{
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {},
        scriptedMiscRecords("begin OnAdd player\nif GetInCell OwnershipRoom == 1\nset found to 1\nendif\nend\n"),
        6);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const auto player = world.getPlayerPtr();
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto item = *player.getClass().getContainerStore(player).add(
        ESM::RefId(*resolver.toFormId(key(0xe00))), 1, false);
    ASSERT_FALSE(item.isInCell());
    const auto source = world.getWorldModel().getPtr(*resolver.toFormId(key(0xb02)));
    ASSERT_EQ(MWWorld::scriptHost(world)->dispatchLootedItem(source, item), item);
    const auto owner = item.getCellRef().getNativeScriptOwner();
    ASSERT_FALSE(owner.isNull());
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto found = std::ranges::find(saved.mScriptInstances, owner, &ESM4::RuntimeScriptInstance::mContext);
    ASSERT_NE(found, saved.mScriptInstances.end());
    ASSERT_EQ(found->mLocals.size(), 1u);
    EXPECT_EQ(found->mLocals.front(), ESM4::RuntimeScriptValue{std::int64_t{1}});
}

TEST(OblivionItemScriptTransfer, BarterRetainsAnOwnedSingletonWithPlayerPickupCode)
{
    MWClass::Ingredient::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, transferableItemRecords(), 2);
    auto& world = fixture.mWorld;
    const auto& store = world.getStore();
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto base = *store.search<ESM4::Npc>(key(0x800));
    base.mAIData.aiFlags = ESM::NPC::Ingredients;
    ESM4::ActorCharacter placed{};
    placed.mId = *resolver.toFormId(key(0xa00));
    placed.mFormKey = key(0xa00);
    placed.mBaseObj = base.mId;
    placed.mBaseKey = key(0x800);
    MWWorld::LiveCellRef<ESM4::Npc> npc(placed, &base);
    const MWWorld::Ptr merchant(&npc, nullptr);

    auto state = transferableIngredientState();
    auto& scripts = *MWWorld::scriptHost(world);
    scripts.restore(state);
    const auto owner = state.mScriptInstances.front().mContext;
    auto goods = MWWorld::OblivionProfileServices::prepareActorInventory(store, resolver, state.mPlayer.mInventory);
    const auto item = goods.front().mReference.getPtr();
    EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, item, false));
    item.getCellRef().setCount(2);
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item, false));
    item.getCellRef().setCount(1);
    item.getCellRef().setNativeScriptOwner({});
    EXPECT_FALSE(MWWorld::canOfferMerchantItem(world, merchant, item, false));
    item.getCellRef().setNativeScriptOwner(owner);

    auto& stock = state.mReferences.emplace_back().mInventory;
    auto sold = MWWorld::OblivionInventory::captureStack(store, resolver, item);
    ASSERT_TRUE(sold);
    sold->mOwner = base.mFormKey;
    ASSERT_TRUE(ESM4::addInventoryItem(stock, *sold));
    state.mPlayer.mInventory.clear();
    scripts.restore(state);
    auto buyback = MWWorld::OblivionProfileServices::prepareActorInventory(store, resolver, stock);
    const auto offer = buyback.front().mReference.getPtr();
    EXPECT_TRUE(MWWorld::canOfferMerchantItem(world, merchant, offer, true));
    EXPECT_EQ(offer.getCellRef().getNativeScriptOwner(), owner);
    ESM4::RuntimeState actual;
    scripts.capture(actual);
    EXPECT_EQ(actual.mScriptInstances, state.mScriptInstances);
}

TEST(OblivionItemScriptTransfer, SaleFramesRemoveOnlyTheCommittedMerchantSingleton)
{
    MWClass::ESM4Container::registerSelf();
    MWClass::ESM4Takeable<ESM4::MiscItem>::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    const auto records = scriptedMiscRecords(
        "begin OnAdd player\nset found to found + 1\nend\n"
        "begin OnSell player\nset found to 10\nreturn\nend\n"
        "begin OnSell\nset found to 0\nend\n"
        "begin GameMode\nif found == 10\nRemoveMe\nendif\nend\n", ownedChestRecords());
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, records, 18);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool mInBarter = true;
        bool isGuiMode() const override { return mInBarter; }
    } windows;
    fixture.mEnvironment.setWindowManager(windows);
    const auto player = world.getPlayerPtr();
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto chest = world.getWorldModel().getResidentPtr(*resolver.toFormId(key(0xb53)));
    ASSERT_FALSE(chest.isEmpty());
    world.getWorldModel().registerPtr(chest);
    auto& stock = chest.getClass().getContainerStore(chest);
    auto& scripts = *MWWorld::scriptHost(world);
    const auto soldOwner = ESM::FormKey::dynamic("inventory-script", 1);
    const auto otherOwner = ESM::FormKey::dynamic("inventory-script", 2);
    world.runtimeStorage()->mNextOblivionDynamicSerial = 3;
    ESM4::RuntimeInventoryItem sold;
    sold.mBase = key(0xe00);
    sold.mCount = 1;
    sold.mScriptOwner = soldOwner;
    auto other = sold;
    other.mScriptOwner = otherOwner;
    auto items = MWWorld::OblivionProfileServices::prepareActorInventory(world.getStore(), resolver, {sold, other});
    for (const auto& item : items)
        stock.add(item.mReference.getPtr(), 1, false);
    ASSERT_TRUE(scripts.supportsInventoryTrade(sold.mBase));

    scripts.dispatchInventorySell(chest, soldOwner, player);
    auto pending = MWWorld::Game::captureRuntimeState(world);
    const auto instance = std::ranges::find(pending.mScriptInstances, soldOwner, &ESM4::RuntimeScriptInstance::mContext);
    ASSERT_NE(instance, pending.mScriptInstances.end());
    ASSERT_EQ(instance->mLocals, (std::vector{ESM4::RuntimeScriptValue{std::int64_t{10}}}));
    ASSERT_EQ(std::distance(stock.begin(), stock.end()), 2);
    auto& active = world.runtimeStorage()->mSnapshots.mActive;
    active = std::make_unique<ESM4::RuntimeState>(ESM4::RuntimeState::deserializeBinary(pending.serializeBinary()));
    scripts.restore(*active);
    scripts.update(0);
    EXPECT_EQ(std::distance(stock.begin(), stock.end()), 2);
    windows.mInBarter = false;
    scripts.update(0);

    ASSERT_NE(stock.begin(), stock.end());
    EXPECT_EQ(stock.begin()->getCellRef().getNativeScriptOwner(), otherOwner);
    EXPECT_EQ(std::distance(stock.begin(), stock.end()), 1);
    const auto completed = MWWorld::Game::captureRuntimeState(world);
    EXPECT_EQ(std::ranges::find(completed.mScriptInstances, soldOwner, &ESM4::RuntimeScriptInstance::mContext),
        completed.mScriptInstances.end());
}

TEST(OblivionItemScriptTransfer, BarterRejectsUnsupportedMerchantEvents)
{
    for (const auto* event : { "OnAdd", "OnSell", "OnDrop player" })
    {
        SCOPED_TRACE(event);
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, transferableItemRecords(event), 2);
        EXPECT_FALSE(MWWorld::scriptHost(fixture.mWorld)->supportsInventoryTrade(key(0xe00)));
        // OnAdd with no recipient filter is safe for a fresh player purchase.
        // A sale would owe a callback on the merchant and stays unsupported.
        MWClass::Ingredient::registerSelf();
        const auto& world = fixture.mWorld;
        MWWorld::ManualRef item(world.getStore(),
            ESM::RefId(*ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xe00))));
        EXPECT_EQ(MWWorld::startsPurchaseScript(fixture.mWorld, item.getPtr()), std::string_view(event) == "OnAdd");
    }
}

TEST(OblivionScriptHit, ClearsCurrentAndRestoredHitsWithoutClearingOtherState)
{
    TestingOpenMW::NativeWorldFixture fixture(false);
    auto& world = fixture.mWorld;
    auto& snapshots = world.runtimeStorage()->mSnapshots;
    snapshots.mActive = std::make_unique<ESM4::RuntimeState>();
    auto& restored = snapshots.mActive->mReferences.emplace_back();
    restored.mKey = key(0xb02);
    const auto spell = key(0xabb);
    const std::string hit = "obscript.hit." + spell.serialize();
    restored.mCustomState[hit] = true;
    restored.mCustomState["obscript.hitpoints"] = std::int64_t(12);

    snapshots.clearScriptHits(world);
    EXPECT_FALSE(restored.mCustomState.contains(hit));
    EXPECT_EQ(restored.mCustomState.at("obscript.hitpoints"), ESM4::RuntimeValue(std::int64_t(12)));

    auto& arriving = snapshots.mActive->mReferences.emplace_back();
    arriving.mKey = key(0xb01);
    snapshots.recordScriptHit(arriving, spell);
    EXPECT_EQ(arriving.mCustomState.at(hit), ESM4::RuntimeValue(true));
    snapshots.clearScriptHits(world);
    EXPECT_FALSE(arriving.mCustomState.contains(hit));
}

TEST(OblivionItemScriptTransfer, UnsupportedDropNeverDelegatesAnOwnedScriptToTheSharedStackMove)
{
    MWClass::Potion::registerSelf();
    TestingOpenMW::NativeWorldFixture fixture(false);
    auto& world = fixture.mWorld;
    ESM::Potion potion{};
    potion.blank();
    MWWorld::ManualRef source(world.getStore(), world.getStore().insert(potion)->mId);
    const auto item = source.getPtr();
    const auto drop = [&] { return Oblivion::playerActions().mDrop(world, {}, item, 1, .5f, .5f); };
    EXPECT_FALSE(drop().has_value());
    const auto owner = ESM::FormKey::dynamic("inventory-script", 1);
    item.getCellRef().setNativeScriptOwner(owner);
    const auto refused = drop();
    ASSERT_TRUE(refused.has_value());
    EXPECT_TRUE(refused->isEmpty());
    EXPECT_EQ(item.getCellRef().getNativeScriptOwner(), owner);
    EXPECT_EQ(item.getCellRef().getCount(), 1);
}

TEST(OblivionItemScriptTransfer, StatelessEquipScriptCanFollowAWorldDrop)
{
    const auto records = record(ESM4::REC_SCPT, 0xe01,
        sub(ESM::fourCC("EDID"), std::string("EquipOnly") + '\0')
            + sub(ESM::fourCC("SCTX"), "scn EquipOnly\nbegin OnEquip player\nreturn\nend\n"))
        + record(ESM4::REC_WEAP, 0xe00, sub(ESM::fourCC("SCRI"), bytes(0xe01u)));
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, records, 2);
    auto& host = *MWWorld::scriptHost(fixture.mWorld);
    EXPECT_FALSE(host.hasInventoryAddEvent(key(0xe00)));
    ASSERT_TRUE(host.hasStatelessInventoryEvents(key(0xe00)));
    const auto dropped = ESM::FormKey::dynamic("reference", 1);
    ASSERT_TRUE(host.prepareItemScriptTransfer(key(0xe00), {}, dropped, true)->commit());
    const auto pickedUp = ESM::FormKey::dynamic("inventory-script", 2);
    ASSERT_TRUE(host.prepareItemScriptTransfer(key(0xe00), dropped, pickedUp)->commit());
    ESM4::RuntimeState saved;
    host.capture(saved);
    ASSERT_EQ(saved.mScriptInstances.size(), 1u);
    EXPECT_EQ(saved.mScriptInstances.front().mContext, pickedUp);
}

TEST(OblivionItemScriptTransfer, TakingAPlacedBookRetainsItsPendingFrameScript)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {},
        transferableItemRecords("GameMode", ESM4::REC_BOOK), 2);
    auto& host = *MWWorld::scriptHost(fixture.mWorld);
    ASSERT_TRUE(host.hasInventoryFrameEvent(key(0xe00)));
    ASSERT_FALSE(host.hasInventoryAddEvent(key(0xe00)));
    ESM4::RuntimeState placed;
    const ObScript::ScriptUnitId unit{key(0xe01), "headless.esm", ObScript::ExecutionContext::Object, {}, {}};
    placed.mScriptInstances.push_back({unit.serialize(), key(0xe02), {std::int64_t{4}}, true});
    host.restore(placed);
    const auto owner = ESM::FormKey::dynamic("inventory-script", 1);
    auto take = host.prepareItemScriptTransfer(key(0xe00), key(0xe02), owner);
    ASSERT_TRUE(take->commit());
    ESM4::RuntimeState actual;
    host.capture(actual);
    placed.mScriptInstances.front().mContext = owner;
    EXPECT_EQ(actual.mScriptInstances, placed.mScriptInstances);
}

TEST(OblivionItemScriptTransfer, TakingPlacedClothingDispatchesItsInventoryScript)
{
    MWClass::Clothing::registerSelf();
    MWClass::ESM4Takeable<ESM4::Clothing>::registerSelf();
    const std::array<float, 6> position{};
    const auto placement = group(6, 0xb00, group(9, 0xb00, record(ESM4::REC_REFR, 0xe02,
        sub(ESM::fourCC("NAME"), bytes(0xe00u)) + sub(ESM::fourCC("DATA"), bytes(position)))));
    auto records = ownershipRecords() + transferableItemRecords("OnAdd player", ESM4::REC_CLOT,
        sub(ESM::fourCC("BMDT"), bytes(std::uint32_t{ESM4::Armor::TES4_Amulet}))) + placement;
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, records, 7);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& room = *world.getPlayerPtr().getCell();
    const auto clothing = room.getPtr(ESM::RefId(*resolver.toFormId(key(0xe00))));
    ASSERT_FALSE(clothing.isEmpty());
    world.getWorldModel().registerPtr(clothing);

    MWWorld::Game::takeReference(world, clothing);

    EXPECT_EQ(clothing.getCellRef().getCount(), 0);
    const auto save = MWWorld::Game::captureRuntimeState(world);
    const auto item = std::ranges::find(save.mPlayer.mInventory, key(0xe00), &ESM4::RuntimeInventoryItem::mBase);
    ASSERT_NE(item, save.mPlayer.mInventory.end());
    ASSERT_FALSE(item->mScriptOwner.isNull());
    const auto script = std::ranges::find(save.mScriptInstances, item->mScriptOwner, &ESM4::RuntimeScriptInstance::mContext);
    ASSERT_NE(script, save.mScriptInstances.end());
    ASSERT_EQ(script->mLocals.size(), 1u);
    EXPECT_EQ(script->mLocals.front(), ESM4::RuntimeScriptValue{std::int64_t{1}});
}

TEST(OblivionItemScriptTransfer, NamedOnAddRemovesOnlyTheItemTransferredToTheRecipient)
{
    TestingOpenMW::InventoryWindowManager windows;
    MWClass::Miscellaneous::registerSelf();
    const std::array<float, 6> position{};
    const auto recipient = record(ESM4::REC_ACHR, 0xe02,
        sub(ESM::fourCC("EDID"), std::string("ScriptedRecipient") + '\0')
        + sub(ESM::fourCC("NAME"), bytes(0x800u)) + sub(ESM::fourCC("DATA"), bytes(position)));
    const auto script = record(ESM4::REC_SCPT, 0xe01,
        sub(ESM::fourCC("EDID"), std::string("TransferEvidence") + '\0')
        + sub(ESM::fourCC("SCTX"), "scn TransferEvidence\nbegin OnAdd ScriptedRecipient\n"
            "if GetContainer == ScriptedRecipient\nRemoveMe\nendif\nend\n"));
    const auto base = record(ESM4::REC_MISC, 0xe00,
        sub(ESM::fourCC("EDID"), std::string("Evidence") + '\0')
        + sub(ESM::fourCC("SCRI"), bytes(0xe01u)) + sub(ESM::fourCC("DATA"), bytes(5u) + bytes(1.f)));
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {},
        packageDoorRecords(0x800, false, recipient) + script + base, 14);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    const ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto player = world.getPlayerPtr();
    auto actorBase = *world.getStore().search<ESM4::Npc>(key(0x800));
    actorBase.mRace = *resolver.toFormId(key(0xb04));
    actorBase.mClass = *resolver.toFormId(key(0xb05));
    world.getStore().getWritable<ESM4::Npc>().insertStatic(actorBase, actorBase.mFormKey);
    const auto actor = player.getCell()->getPtr(ESM::RefId(*resolver.toFormId(key(0x800))));
    ASSERT_FALSE(actor.isEmpty());
    world.getWorldModel().registerPtr(actor);
    ASSERT_EQ(actor.getCellRef().getFormKey(), key(0xe02));
    const auto id = ESM::RefId(*resolver.toFormId(key(0xe00)));
    auto& inventory = actor.getClass().getContainerStore(actor);
    const auto existing = *inventory.add(id, 1, false);
    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xe00), 1, {}, true), 1);
    const auto item = *player.getClass().getInventoryStore(player).begin();
    ASSERT_EQ(item.getCellRef().getRefId(), id);
    const auto scriptOwner = item.getCellRef().getNativeScriptOwner();
    ASSERT_FALSE(scriptOwner.isNull());
    MWMechanics::MechanicsManager mechanics{Oblivion::actorRules()};
    fixture.mEnvironment.setMechanicsManager(mechanics);
    fixture.mEnvironment.setWindowManager(windows);
    MWGui::InventoryItemModel playerModel(player);
    MWGui::ContainerItemModel recipientModel(actor);

    EXPECT_TRUE(playerModel.moveItem(MWGui::ItemStack(item, &playerModel, 1), 1, &recipientModel).isEmpty());

    EXPECT_EQ(MWWorld::Game::playerItemCount(world, key(0xe00)), 0);
    EXPECT_EQ(existing.getCellRef().getCount(), 1);
    EXPECT_EQ(inventory.count(id), 1);
    const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    EXPECT_EQ(std::ranges::find(saved.mScriptInstances, scriptOwner, &ESM4::RuntimeScriptInstance::mContext),
        saved.mScriptInstances.end());
}

TEST(OblivionItemScriptTransfer, CancellationAndRoundTripPreserveLocalsAndOnLoad)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, transferableItemRecords(), 2);
    auto& host = *MWWorld::scriptHost(fixture.mWorld);
    const auto saved = transferableIngredientState();
    host.restore(saved);
    const auto inventory = saved.mScriptInstances.front().mContext;
    const auto world = ESM::FormKey::dynamic("native-reference", 2);
    {
        auto canceled = host.prepareItemScriptTransfer(key(0xe00), inventory, world);
        ASSERT_TRUE(canceled->isValid());
    }
    ESM4::RuntimeState actual;
    host.capture(actual);
    EXPECT_EQ(actual.mScriptInstances, saved.mScriptInstances);
    auto transfer = host.prepareItemScriptTransfer(key(0xe00), inventory, world);
    auto competing = host.prepareItemScriptTransfer(key(0xe00), inventory, world);
    ASSERT_TRUE(transfer->commit());
    EXPECT_FALSE(transfer->commit());
    EXPECT_FALSE(competing->isValid());
    EXPECT_FALSE(competing->commit());
    host.capture(actual);
    auto expected = saved.mScriptInstances;
    expected.front().mContext = world;
    EXPECT_EQ(actual.mScriptInstances, expected);
    auto back = host.prepareItemScriptTransfer(key(0xe00), world, inventory);
    ASSERT_TRUE(back->commit());
    host.capture(actual);
    EXPECT_EQ(actual.mScriptInstances, saved.mScriptInstances);
}

TEST(OblivionItemScriptTransfer, RestoreClearAndMissingSourceRejectStalePublication)
{
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, transferableItemRecords(), 2);
    auto& host = *MWWorld::scriptHost(fixture.mWorld);
    const auto saved = transferableIngredientState();
    host.restore(saved);
    const auto from = saved.mScriptInstances.front().mContext;
    const auto to = ESM::FormKey::dynamic("native-reference", 2);
    EXPECT_THROW(host.prepareItemScriptTransfer(key(0xe00), to, from), std::invalid_argument);
    EXPECT_THROW(host.prepareItemScriptTransfer(key(0xe00), from, from), std::invalid_argument);
    auto beforeRestore = host.prepareItemScriptTransfer(key(0xe00), from, to);
    host.restore(saved);
    EXPECT_FALSE(beforeRestore->commit());
    auto occupied = saved;
    occupied.mScriptInstances.push_back(saved.mScriptInstances.front());
    occupied.mScriptInstances.back().mContext = to;
    host.restore(occupied);
    EXPECT_THROW(host.prepareItemScriptTransfer(key(0xe00), from, to), std::invalid_argument);
    host.restore(saved);
    auto beforeClear = host.prepareItemScriptTransfer(key(0xe00), from, to);
    host.clear();
    EXPECT_FALSE(beforeClear->isValid());
    EXPECT_FALSE(beforeClear->commit());
}

TEST(OblivionQuestItems, ReleasingNativeInventoryItemsRestoresWeightAndPersistsFlags)
{
    TestingOpenMW::NativeWorldFixture fixture(true, false, false, {}, {}, ownershipRecords(), 4);
    auto& world = fixture.mWorld;
    setupPlayer(world);
    auto& store = world.getStore();
    ESM::FormKeyResolver resolver(world.getContentFiles());
    const auto check = [&]<class Record>(Record item, unsigned localId, float weight) {
        const auto base = key(localId);
        item.mId = *resolver.toFormId(base);
        item.mFlags = ESM4::Rec_Persistent;
        item.mData.weight = weight;
        store.getWritable<Record>().insertStatic(item, base);
        const ESM::RefId id(item.mId);
        auto definition = MWWorld::OblivionProfileServices::itemDefinition(store, id, &world);
        ASSERT_TRUE(definition);
        EXPECT_TRUE(definition->mQuestItem);
        EXPECT_FLOAT_EQ(definition->mWeight, 0.f);
        MWWorld::scriptHost(world)->call("SetQuestObject", {}, {ref(localId), std::int64_t(0)}, {}, {});
        definition = MWWorld::OblivionProfileServices::itemDefinition(store, id, &world);
        ASSERT_TRUE(definition);
        EXPECT_FALSE(definition->mQuestItem);
        EXPECT_FLOAT_EQ(definition->mWeight, weight);
        EXPECT_FLOAT_EQ(MWWorld::oblivionQuestItemWeight(world, id, 0.f), weight);
    };
    check(ESM4::Weapon{}, 0xb10, 5.f);
    check(ESM4::MiscItem{}, 0xb11, 2.f);
    ESM4::Armor helm{};
    helm.mArmorFlags = ESM4::Armor::TES4_Head;
    check(helm, 0xb12, 4.f);
    check(ESM4::SoulGem{}, 0xb13, 1.f);
    const auto restored = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    EXPECT_FALSE(restored.mQuestBookFlags.at(key(0xb10)));
    EXPECT_FALSE(restored.mQuestBookFlags.at(key(0xb11)));
    EXPECT_FALSE(restored.mQuestBookFlags.at(key(0xb12)));
    EXPECT_FALSE(restored.mQuestBookFlags.at(key(0xb13)));
}
