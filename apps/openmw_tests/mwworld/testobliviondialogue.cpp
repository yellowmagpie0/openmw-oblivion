#include <games/oblivion/scene/rules.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <apps/openmw/mwgui/presentationrules.hpp>
#include <apps/openmw/mwgui/consolerules.hpp>
#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/rules/dialoguevoices.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <apps/openmw/mwworld/contentsetup.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <apps/openmw/session.hpp>
#include <games/oblivion/mechanics/actors.hpp>
#include <games/oblivion/ui/questguidance.hpp>
#include <games/oblivion/ui/questjournal.hpp>
#include "apps/openmw/mwlua/localscripts.hpp"
#include "apps/openmw/mwgui/tooltips.hpp"
#include <games/oblivion/world/oblivionactorstats.hpp>
#include "games/oblivion/mechanics/combatselection.hpp"
#include <components/esm4/loadbsgn.hpp>
#include <utility>
#include "oblivionworldfixture.hpp"
#include "inventorywindowmanager.hpp"

#include "games/oblivion/classes/oblivionnpc.hpp"
#include "games/oblivion/classes/esm4interactive.hpp"
#include <components/esm4/loadrefr.hpp>
#include "apps/openmw/mwclass/npc.hpp"
#include "apps/openmw/mwclass/misc.hpp"
#include "apps/openmw/mwclass/potion.hpp"
#include "apps/openmw/mwclass/ingredient.hpp"
#include <components/esm3/loadingr.hpp>
#include <components/esm4/loadingr.hpp>
#include <games/oblivion/ui/liveeffects.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm3/loadalch.hpp>
#include "apps/openmw/mwclass/armor.hpp"
#include "apps/openmw/mwclass/weapon.hpp"
#include "apps/openmw/mwworld/containerstore.hpp"
#include "apps/openmw/mwworld/datetimemanager.hpp"
#include "apps/openmw/mwworld/manualref.hpp"
#include "apps/openmw/mwdialogue/dialoguemanagerimp.hpp"
#include "games/oblivion/mechanics/oblivionai.hpp"
#include <games/oblivion/mechanics/oblivionscriptlos.hpp>
#include "apps/openmw/mwmechanics/mechanicsmanagerimp.hpp"
#include "apps/openmw/mwmechanics/movement.hpp"
#include "apps/openmw/mwmechanics/disease.hpp"
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include "apps/openmw/mwphysics/physicssystem.hpp"
#include "apps/openmw/mwworld/cellstore.hpp"
#include "apps/openmw/mwworld/esmstore.hpp"
#include "games/oblivion/scripts/oblivionscriptmanager.hpp"
#include "apps/openmw/mwworld/globals.hpp"
#include "apps/openmw/mwstate/statemanagerimp.hpp"
#include "apps/openmw/mwsound/soundmanagerimp.hpp"
#include <components/settings/values.hpp>
#include <components/esm3/dialoguestate.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/loadinglistener/loadinglistener.hpp>
#include <format>
#include <sstream>
#include "apps/openmw/mwworld/worldmodel.hpp"

#include <components/compiler/extensions.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/dialogue.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadcsty.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadefsh.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm3/loadclas.hpp>
#include "games/oblivion/mechanics/oblivioncharactergen.hpp"
#include "games/oblivion/scene/obliviondooranimation.hpp"
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/mechanics/magichit.hpp>
#include <games/oblivion/world/obliviongate.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/esm4/loaddoor.hpp>
#include <games/oblivion/world/oblivionenablestate.hpp>
#include "games/oblivion/mechanics/oblivionbounditems.hpp"
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadammo.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <components/esm4/magiceffectid.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/rules/referenceflags.hpp>
#include "apps/openmw/mwworld/player.hpp"
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadlscr.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadpack.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/translation/translation.hpp>
#include <components/vfs/filesystemarchive.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/shadow.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/shader/shadermanager.hpp>

#include <osg/Geode>
#include <osg/Geometry>
#include <osgDB/WriteFile>

#include <gtest/gtest.h>

#include <functional>
#include <tuple>
#include <cmath>
#include <limits>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    template<class T> std::string bytes(const T& value)
    {
        return {reinterpret_cast<const char*>(&value), sizeof(value)};
    }
    std::string sub(std::uint32_t tag, const std::string& data)
    {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    }
    std::string record(std::uint32_t tag, std::uint32_t id, const std::string& data)
    {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size())) + bytes(0u) + bytes(id) + bytes(0u) + data;
    }
    std::string topic(std::uint32_t id, const std::string& name, const std::string& label,
        std::uint8_t type = ESM4::DTYP_Topic)
    {
        return record(ESM4::REC_DIAL, id, sub(ESM::fourCC("EDID"), name + '\0')
            + sub(ESM::fourCC("FULL"), label + '\0') + sub(ESM::fourCC("DATA"), std::string(1, char(type))));
    }
    std::string response(std::uint32_t id, unsigned char flags, std::uint32_t next = 0, int stage = -1)
    {
        auto data = sub(ESM::fourCC("DATA"), std::string{char(0), char(0), char(flags)})
            + sub(ESM::fourCC("QSTI"), bytes(0x900u));
        ESM4::TargetResponseData text{};
        text.responseNo = 1;
        data += sub(ESM::fourCC("TRDT"), bytes(text).substr(0, 16))
            + sub(ESM::fourCC("NAM1"), std::string("First response\0", 15));
        if (next)
        {
            text.responseNo = 2;
            data += sub(ESM::fourCC("TRDT"), bytes(text).substr(0, 16))
                + sub(ESM::fourCC("NAM1"), std::string("Second response\0", 16))
                + sub(ESM::fourCC("TCLT"), bytes(next))
                + sub(ESM::fourCC("TCLT"), bytes(0x905u));
        }
        if (stage >= 0)
        {
            ESM4::AIPackage::CTDA condition{};
            condition.fnIndex = 58;
            condition.param1 = 0x900;
            condition.compValue = static_cast<float>(stage);
            data += sub(ESM::fourCC("CTDA"), bytes(condition));
        }
        data += sub(ESM::fourCC("SCTX"), next ? "setstage MenuQuest 20\n" : "setstage MenuQuest 30\n");
        return record(ESM4::REC_INFO, id, data);
    }
    std::string group(std::uint32_t parent, const std::string& info)
    {
        return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + info.size()))
            + bytes(parent) + bytes(7u) + bytes(0u) + info;
    }
    std::string cellGroup(unsigned kind, unsigned label, const std::string& data)
    {
        return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
            + bytes(label) + bytes(kind) + bytes(0u) + data;
    }
    std::string menuRecords(unsigned char flags)
    {
        return record(ESM4::REC_QUST, 0x900, sub(ESM::fourCC("EDID"), std::string("MenuQuest\0", 10))
            + sub(ESM::fourCC("DATA"), std::string{char(1), char(50)}))
            + topic(0x901, "GREETING", "Greeting") + group(0x901, response(0x902, flags, 0x903))
            + topic(0x903, "ContinueTopic", "Continue through the passage")
            + group(0x903, response(0x904, ESM4::INFO_Goodbye, 0, 20))
            + topic(0x905, "HiddenTopic", "This question must stay hidden")
            + group(0x905, response(0x906, ESM4::INFO_Goodbye, 0, 99))
            + record(ESM4::REC_MISC, 0xf, sub(ESM::fourCC("EDID"), std::string("Gold001\0", 8))
                + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(0.f)));
    }
    ESM::FormKey key(std::uint32_t id) { return ESM::FormKey::content("headless.esm", id); }

    std::string hitSourceRecords()
    {
        const auto children = [](unsigned kind, const std::string& data, unsigned label = 0xb20) {
            return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
                + bytes(label) + bytes(kind) + bytes(0u) + data;
        };
        const std::array<float, 6> position{0,-60,0,0,0,0};
        return record(ESM4::REC_WEAP, 0xb21, sub(ESM::fourCC("EDID"), std::string("TestBlade\0", 10)))
            + children(0, record(ESM4::REC_CELL, 0xb20,
            sub(ESM::fourCC("EDID"), std::string("HitTestRoom\0", 12))
            + sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))), ESM4::REC_CELL)
            + children(6, children(9, record(ESM4::REC_ACHR, 0xa01,
                sub(ESM::fourCC("EDID"), std::string("HitSourceRef\0", 13))
                + sub(ESM::fourCC("NAME"), bytes(0x800u))
                + sub(ESM::fourCC("DATA"), bytes(position)))));
    }

    struct Callback : MWBase::DialogueManager::ResponseCallback
    {
        std::vector<std::string> mResponses;
        std::function<void()> mObserver;
        void addResponse(std::string_view, std::string_view text) override
        {
            mResponses.emplace_back(text);
            if (mObserver) mObserver();
        }
    };

    struct MenuFixture;
    void prepareSaveableMenuPlayer(MenuFixture& f);

    struct MenuFixture
    {
        TestingOpenMW::NativeWorldFixture mFixture;
        Compiler::Extensions mExtensions;
        Translation::Storage mTranslation;
        std::unique_ptr<MWDialogue::DialogueManager> mMenuOwner
            = OMW::makeSession(ESM::GameProfile::Oblivion)->createDialogueManager(mExtensions, mTranslation);
        MWDialogue::DialogueManager& mMenu = *mMenuOwner;
        MWWorld::Ptr mActor;
        explicit MenuFixture(unsigned char flags = ESM4::INFO_SayOnce, bool shifted = false,
            const std::string& hitScript = {}, bool rumors = false, const std::string& extraRecord = {})
            : mFixture(shifted, false, !hitScript.empty(), hitScript, {}, menuRecords(flags)
                + (hitScript.empty() ? std::string{} : hitSourceRecords())
                + (rumors ? topic(0x907, "INFOGENERAL", "News", ESM4::DTYP_Conversation)
                    + group(0x907, response(0x908, ESM4::INFO_SayOnce, 0, 20)) : std::string{}) + extraRecord,
                (hitScript.empty() ? 8 : 11) + (rumors ? 2 : 0) + (extraRecord.empty() ? 0 : 1))
        {
            auto& world = mFixture.mWorld;
            MWClass::Npc::registerSelf();
            MWClass::Miscellaneous::registerSelf();
            MWClass::OblivionNpc::registerSelf();
            world.setupPlayer();
            const auto* base = world.getStore().search<ESM4::Npc>(key(0x800));
            ESM4::Race race{};
            race.mId = {0x810, base->mId.mContentFile};
            race.mAttribMale = {40, 40, 40, 40, 40, 40, 40, 40};
            race.mAttribFemale = race.mAttribMale;
            world.getStore().getWritable<ESM4::Race>().insertStatic(race, key(0x810));
            auto npc = *base;
            npc.mRace = race.mId;
            world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            base = world.getStore().search<ESM4::Npc>(key(0x800));
            ESM4::ActorCharacter placed{};
            placed.mId = {0xa00, base->mId.mContentFile};
            placed.mFormKey = key(0xa00);
            placed.mBaseObj = base->mId;
            placed.mBaseKey = key(0x800);
            // Native history needs a real saved reference, not a draft-only Ptr.
            ESM4::Cell nativeCell{};
            nativeCell.mId = ESM::RefId(ESM::FormId{0xb32, base->mId.mContentFile});
            nativeCell.mFormKey = key(0xb32);
            nativeCell.mCellFlags = ESM4::CELL_Interior;
            nativeCell.mEditorId = "DialogueMenuRoom";
            world.getStore().getWritable<ESM4::Cell>().insertStatic(nativeCell, nativeCell.mFormKey);
            placed.mParent = nativeCell.mId;
            placed.mParentKey = nativeCell.mFormKey;
            world.getStore().getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
            MWWorld::LiveCellRef<ESM4::Npc> live(placed, base);
            auto& cell = world.getWorldModel().getCell(nativeCell.mId);
            mActor = MWWorld::Ptr(cell.insert(&live), &cell);
            world.getWorldModel().registerPtr(mActor);
            world.getPlayer().setCell(&cell);
            if (!MWWorld::Game::activateActor(world, mActor)) throw std::runtime_error("cannot activate menu actor");
            prepareSaveableMenuPlayer(*this);
        }
        int stage() const
        {
            ESM4::RuntimeState state;
            MWWorld::scriptHost(mFixture.mWorld)->capture(state);
            for (const auto& quest : state.mQuests)
                if (quest.mQuest == key(0x900)) return quest.mStage;
            return -1;
        }
        std::uint64_t sequence() const
        {
            ESM4::RuntimeState state;
            MWWorld::scriptHost(mFixture.mWorld)->capture(state);
            return state.mScriptEventSequence;
        }
    };
    void prepareSaveableMenuPlayer(MenuFixture& f)
    {
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        const auto file = f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
        ESM4::Class cls{};
        cls.mId = {0xb30, file};
        cls.mData.mFavoredAttributes = {0, 1};
        for (std::size_t i = 0; i < 7; ++i) cls.mData.mMajorSkills[i] = 12 + i;
        store.getWritable<ESM4::Class>().insertStatic(cls, key(0xb30));
        ESM::Race sharedRace; sharedRace.blank(); sharedRace.mId = ESM::RefId(ESM::FormId{0x810, file});
        store.getWritable<ESM::Race>().insertStatic(sharedRace);
        ESM::Class sharedClass; sharedClass.blank(); sharedClass.mId = ESM::RefId(cls.mId);
        store.getWritable<ESM::Class>().insertStatic(sharedClass);
        auto playerBase = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        playerBase.mRace = sharedRace.mId; playerBase.mClass = sharedClass.mId;
        auto prepared = store.preparePlayerRecord(playerBase);
        world.getPlayer().set(prepared.commit());
        ESM4::Cell cell{};
        cell.mId = ESM::RefId(ESM::FormId{0xb31, file});
        cell.mFormKey = key(0xb31);
        cell.mEditorId = "CrimeGoldRoom";
        cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        auto& room = world.getWorldModel().getCell(cell.mId);
        f.mActor = f.mActor.getCell()->moveTo(f.mActor, &room);
        world.getWorldModel().registerPtr(f.mActor);
        world.getPlayer().setCell(&room);
        auto source = *f.mActor.get<ESM4::Npc>()->mBase;
        source.mId = {7, file + 1}; source.mFormKey = ESM::FormKey::content("Oblivion.esm", 7);
        store.getWritable<ESM4::Npc>().insertStatic(source, source.mFormKey);
        if (!MWWorld::Game::initializePlayerActor(world)) throw std::runtime_error("cannot initialize saveable menu Player");
    }

}

TEST(OblivionDialogueMenu, GuardsCanFaceThePlayerMidTurnWithoutInterruptingSpecialPoses)
{
    for (const auto* group : {"idle", "handtohandidle", "bowidle", "staffidle", "walkforward",
             "turnleft", "turnright", "runleft", "runright"})
        EXPECT_TRUE(Oblivion::canStandForDialogue(group)) << group;
    for (const auto* group : {"", "swimidle", "swimturnright", "blockidle", "bowattack",
             "jumpstart", "deathidle", "dialoguestandingidle"})
        EXPECT_FALSE(Oblivion::canStandForDialogue(group)) << group;
}

TEST(OblivionDialogueMenu, CloseGreetingsNeedRoomEvenWhenFacingThePlayer)
{
    using Oblivion::needsDialoguePortrait;
    EXPECT_TRUE(needsDialoguePortrait(0.f, false, 0.f, 0.f));
    EXPECT_TRUE(needsDialoguePortrait(12.f, false, 1.f, 1.f));
    EXPECT_TRUE(needsDialoguePortrait(12.f, true, 1.f, 1.f));
    EXPECT_FALSE(needsDialoguePortrait(80.f, false, -1.f, 60.f));
    EXPECT_FALSE(needsDialoguePortrait(80.f, true, 1.f, 10.f));
    EXPECT_TRUE(needsDialoguePortrait(80.f, true, -1.f, 10.f));
    EXPECT_TRUE(needsDialoguePortrait(80.f, true, 1.f, 60.f));
}

TEST(OblivionDialogueMenu, PortraitKeepsFaceSizeAcrossFieldsOfViewAndSeatedGreetings)
{
    using Oblivion::dialoguePortraitDistance;
    constexpr float height = 112.f;
    const auto distance = dialoguePortraitDistance(height, 1.3f);
    EXPECT_NEAR(distance, 27.7f, 0.1f);
    EXPECT_NEAR(dialoguePortraitDistance(height, 2.f) / 2.f, distance / 1.3f, 0.01f);
    EXPECT_NEAR(dialoguePortraitDistance(70.f, 1.3f), distance, 2.f);
    EXPECT_EQ(dialoguePortraitDistance(70.f, 0.5f), 22.f);
    EXPECT_EQ(dialoguePortraitDistance(124.f, 5.f), 62.f);
}

TEST(OblivionDialogueMenu, ScriptCrimeGoldCommandsRouteActorBountyAndPreserveFractionalDeltaAcrossSave)
{
    for (bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        auto& combat = *MWMechanics::combatService(world);
        auto& scripts = *MWWorld::scriptHost(world);
        const auto settings = MWWorld::resolveOblivionPlayerDynamicBaseSettings(store);
        for (int scenario : {0, 1, 2}) // NPC, Player normal realm, Player alternate realm.
        {
            SCOPED_TRACE(scenario);
            const bool player = scenario != 0;
            const auto actor = player ? world.getPlayerPtr() : f.mActor;
            const auto actorKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
            auto values = *combat.findActorValues(actorKey);
            values.mBounty = ESM4::CrimeBountyState{.25f, player ? .5f : 0.f};
            values.mPlayerInShiveringIsles = scenario == 2;
            values.mValues[37].mModifiers = {.5f, -3.25f, -.25f};
            if (player) combat.publishPlayerValues(world.getPlayer(), values, settings);
            else combat.publishNonPlayerValues(actor, values);
            ObScript::RuntimeContext context; context.mSelf = actorKey;
            scripts.call("SetCrimeGold", {}, {std::int64_t{10}}, context, {});
            const auto* changed = combat.findActorValues(actorKey);
            ASSERT_TRUE(changed && changed->mBounty);
            EXPECT_EQ(changed->mValues[37].mModifiers, values.mValues[37].mModifiers);
            EXPECT_EQ(changed->mBounty->mNormal, scenario == 2 ? .25f : 9.25f);
            EXPECT_EQ(changed->mBounty->mShiveringIsles, scenario == 2 ? 9.5f : player ? .5f : 0.f);
            EXPECT_DOUBLE_EQ(ObScript::asNumber(scripts.call("GetCrimeGold", {}, {}, context, {})),
                scenario == 2 ? 9.5 : 9.25);
            scripts.call("ModCrimeGold", {}, {std::int64_t{600}}, context, {});
            scripts.call("ModCrimeGold", {}, {std::int64_t{-500}}, context, {});
            changed = combat.findActorValues(actorKey);
            ASSERT_TRUE(changed && changed->mBounty);
            EXPECT_EQ(changed->mBounty->mNormal, scenario == 2 ? .25f : 109.25f);
            EXPECT_EQ(changed->mBounty->mShiveringIsles, scenario == 2 ? 109.5f : player ? .5f : 0.f);
            const auto snapshot = MWWorld::Game::captureRuntimeState(world);
            const auto restored = ESM4::RuntimeState::deserializeBinary(snapshot.serializeBinary());
            const auto saved = std::ranges::find(restored.mNativeActorValues, actorKey,
                &ESM4::RuntimeActorValues::mActor);
            ASSERT_NE(saved, restored.mNativeActorValues.end());
            EXPECT_EQ(saved->mBounty, changed->mBounty);
            EXPECT_EQ(scripts.playerMiscStat(4), player ? 609u : 0u);
            if (player)
                EXPECT_EQ(restored.mPlayer.mActorValues.at("pc_misc_stat.4"), 609);
            scripts.call("SetCrimeGold", {}, {std::int64_t{-5}}, context, {});
            EXPECT_EQ(combat.crimeBounty(actorKey), scenario == 2 ? -5.f : 0.f);
            scripts.call("ModCrimeGold", {}, {std::int64_t{-500}}, context, {});
            EXPECT_EQ(combat.crimeBounty(actorKey), scenario == 2 ? -505.f : 0.f);
            EXPECT_EQ(scripts.playerMiscStat(4), player ? 609u : 0u);
            EXPECT_THROW(scripts.call("ModCrimeGold", {}, {}, context, {}), ObScript::RuntimeError);
            EXPECT_THROW(scripts.call("SetCrimeGold", {}, {}, context, {}), ObScript::RuntimeError);
            EXPECT_THROW(scripts.call("SetCrimeGold", {}, {std::int64_t{1}, std::int64_t{2}}, context, {}),
                ObScript::RuntimeError);
        }
    }
}

TEST(OblivionDialogueMenu, FactionRankDifferenceUsesSecondActorAndZeroForMissingMembership)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        const auto base = *f.mActor.get<ESM4::Npc>()->mBase;
        ESM4::Faction faction{};
        faction.mId = {0xd00, base.mId.mContentFile}; faction.mFormKey = key(0xd00);
        faction.mFactionFlags = 0;
        store.getWritable<ESM4::Faction>().insertStatic(faction, faction.mFormKey);
        auto peer = base; peer.mId = {0xd01, base.mId.mContentFile}; peer.mFormKey = key(0xd01);
        store.getWritable<ESM4::Npc>().insertStatic(peer, peer.mFormKey);
        ESM4::ActorCharacter placed{};
        placed.mId = {0xd03, base.mId.mContentFile}; placed.mFormKey = key(0xd03);
        placed.mBaseObj = peer.mId; placed.mBaseKey = peer.mFormKey;
        store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
        auto& scripts = *MWWorld::scriptHost(world);
        ObScript::RuntimeContext context; context.mSelf = f.mActor.getCellRef().getFormKey();
        ESM4::PackageCondition condition{};
        condition.mFunction = 60;
        condition.mParameter1.mReferenceKey = faction.mFormKey;
        condition.mParameter2.mReferenceKey = placed.mFormKey;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        for (const auto [selfRank, peerRank, expected] : std::vector<std::tuple<int,int,int>>{
                 {5,2,3}, {2,5,-3}, {-1,5,0}, {5,-1,0}, {-1,-1,0}, {-2,3,-5}})
        {
            SCOPED_TRACE(selfRank);
            SCOPED_TRACE(peerRank);
            ASSERT_TRUE(MWWorld::Game::setFactionRank(world, context.mSelf, faction.mFormKey, selfRank));
            ASSERT_TRUE(MWWorld::Game::setFactionRank(world, placed.mFormKey, faction.mFormKey, peerRank));
            const std::vector<ObScript::Value> args{
                ObScript::ReferenceValue{faction.mFormKey, {}}, ObScript::ReferenceValue{placed.mFormKey, {}}};
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetFactionRankDifference", {}, args, context, {})), expected);
            condition.mComparisonValue = expected;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
                std::span(&condition, 1)), ESM4::ConditionResult::True);
        }
        condition.mParameter2.mReferenceKey = key(0xdead);
        condition.mComparisonValue = 0;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
            std::span(&condition,1)), ESM4::ConditionResult::True);
    }
}

TEST(OblivionDialogueMenu, ScriptedElementalShieldOwnsDefenseAndResistanceOnce)
{
    MenuFixture fixture;
    auto& world = fixture.mFixture.mWorld;
    auto& store = world.getStore();
    auto& scripts = *MWWorld::scriptHost(world);
    const auto file = fixture.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
    ObScript::RuntimeContext context;
    context.mSelf = fixture.mActor.getCellRef().getFormKey();

    ESM4::EffectSetting setting{};
    setting.mId = {0xe20, file};
    setting.mFormKey = key(0xe20);
    setting.mEffectCode = ESM::fourCC("FRSH");
    setting.mData.emplace();
    setting.preparePassiveValueModifierDefinition(nullptr);
    store.getWritable<ESM4::EffectSetting>().insertStatic(setting, setting.mFormKey);

    ESM4::Spell shield{};
    shield.mId = {0xe00, file};
    shield.mFormKey = key(0xe00);
    shield.mData = ESM4::SpellData{4, 0, 0, 0, {}};
    shield.mEffects.push_back({ESM::fourCC("FRSH"), 20, 0, 0, 0, 62, {}});
    store.getWritable<ESM4::Spell>().insertStatic(shield, shield.mFormKey);
    const std::vector<ObScript::Value> grant{ObScript::ReferenceValue{shield.mFormKey, {}}};
    const auto value = [&](int av) { return MWWorld::Game::getScriptActorValue(world, context.mSelf, av, false).value(); };
    const auto defense = value(43);
    const auto frost = value(62);
    scripts.call("AddSpell", {}, grant, context, {});
    scripts.call("AddSpell", {}, grant, context, {});
    EXPECT_EQ(value(43), defense + 20);
    EXPECT_EQ(value(62), frost + 20);
    scripts.call("RemoveSpell", {}, grant, context, {});
    scripts.call("RemoveSpell", {}, grant, context, {});
    EXPECT_EQ(value(43), defense);
    EXPECT_EQ(value(62), frost);
}

TEST(OblivionDialogueMenu, ScriptedTimedAbilityBelongsToTheExplicitNpcRecipient)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto& scripts = *MWWorld::scriptHost(world);
    auto& combat = *MWMechanics::combatService(world);
    const auto file = f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
    ESM4::Spell ability{};
    ability.mId = {0xe00, file};
    ability.mFormKey = key(0xe00);
    ability.mData = ESM4::SpellData{ESM4::SpellData::Ability, 0, 0, 0, {}};
    ability.mEffects.push_back({ESM::fourCC("DGHE"), 10, 0, 1000, 0, ESM4::AV::Health, {}});
    store.getWritable<ESM4::Spell>().insertStatic(ability, ability.mFormKey);

    ObScript::RuntimeContext context;
    context.mSelf = ESM::FormKey::dynamic("player", 1);
    const auto& actor = f.mActor.getCellRef().getFormKey();
    const ObScript::Value target = ObScript::ReferenceValue{actor, {}};
    const std::vector<ObScript::Value> grant{ObScript::ReferenceValue{ability.mFormKey, {}}};
    scripts.call("AddSpell", target, grant, context, {});
    scripts.call("AddSpell", target, grant, context, {});
    auto values = *combat.findActorValues(actor);
    ASSERT_EQ(values.mTimedMagic.size(), 1);
    EXPECT_EQ(values.mTimedMagic.front().mSource, ability.mFormKey);
    EXPECT_TRUE(combat.findActorValues(context.mSelf)->mTimedMagic.empty());
    EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, values.mTimedMagic.front(), nullptr));
    EXPECT_FLOAT_EQ(ESM4::advanceTimedMagic(values, .5f, false), 5);
    scripts.call("RemoveSpell", target, grant, context, {});
    EXPECT_TRUE(combat.findActorValues(actor)->mTimedMagic.empty());
}

TEST(OblivionDialogueMenu, ScriptedInvisibilityLastsUntilAQualifyingSelfDispel)
{
    MenuFixture fixture;
    auto& world = fixture.mFixture.mWorld;
    auto& store = world.getStore();
    auto& scripts = *MWWorld::scriptHost(world);
    const auto file = fixture.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
    ObScript::RuntimeContext context;
    context.mSelf = fixture.mActor.getCellRef().getFormKey();

    ESM4::EffectSetting setting{};
    setting.mId = {0xe20, file};
    setting.mFormKey = key(0xe20);
    setting.mEffectCode = ESM4::EFI_INVI;
    setting.mData.emplace();
    setting.mData->mFlags = 0x1000972;
    setting.preparePassiveValueModifierDefinition(nullptr);
    store.getWritable<ESM4::EffectSetting>().insertStatic(setting, setting.mFormKey);

    ESM4::Spell invisibility{};
    invisibility.mId = {0xe00, file};
    invisibility.mFormKey = key(0xe00);
    invisibility.mData = ESM4::SpellData{4, 4, 0, 0, {}};
    invisibility.mEffects.push_back({ESM4::EFI_INVI, 0, 0, 0, 0, 47, {}});
    store.getWritable<ESM4::Spell>().insertStatic(invisibility, invisibility.mFormKey);

    ESM4::Spell dispel{};
    dispel.mId = {0xe01, file};
    dispel.mFormKey = key(0xe01);
    dispel.mData.emplace();
    dispel.mEffects.push_back({ESM4::EFI_DSPL, 3, 0, 0, 0, 69, {}});
    store.getWritable<ESM4::Spell>().insertStatic(dispel, dispel.mFormKey);

    const std::vector<ObScript::Value> grant{ObScript::ReferenceValue{invisibility.mFormKey, {}}};
    const std::vector<ObScript::Value> cast{ObScript::ReferenceValue{dispel.mFormKey, {}},
        ObScript::ReferenceValue{context.mSelf, {}}};
    const auto active = [&] { return MWWorld::Game::getScriptActorValue(world, context.mSelf, 47, false); };
    const auto hasInvisibility = [&] {
        return ObScript::asInteger(scripts.call("HasMagicEffect", {},
            {ObScript::ReferenceValue{setting.mFormKey, {}}}, context, {}));
    };

    scripts.call("AddSpell", {}, grant, context, {});
    scripts.call("AddSpell", {}, grant, context, {});
    EXPECT_EQ(active(), 1.0);
    EXPECT_EQ(hasInvisibility(), 1);
    scripts.call("Cast", {}, cast, context, {});
    EXPECT_EQ(active(), 1.0);

    dispel.mEffects.front().mMagnitude = 75;
    store.getWritable<ESM4::Spell>().insertStatic(dispel, dispel.mFormKey);
    scripts.call("Cast", {}, cast, context, {});
    scripts.call("Cast", {}, cast, context, {});
    EXPECT_EQ(active(), 0.0);
    EXPECT_EQ(hasInvisibility(), 0);
}

TEST(OblivionDialogueMenu, ScriptFactionRankSharesBaseAndRestoresMembershipWithoutEditingContent)
{
    for (bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        auto& combat = *MWMechanics::combatService(world);
        auto& scripts = *MWWorld::scriptHost(world);
        auto base = *f.mActor.get<ESM4::Npc>()->mBase;
        ESM4::Faction existing{};
        existing.mId = {0xd04, base.mId.mContentFile}; existing.mFormKey = key(0xd04);
        existing.mFactionFlags = 0;
        store.getWritable<ESM4::Faction>().insertStatic(existing, existing.mFormKey);
        base.mFactions = {{existing.mId.toUint32(), 2, 0, 0, 0}};
        base.mFaction = base.mFactions.front();
        store.getWritable<ESM4::Npc>().insertStatic(base, base.mFormKey);
        const auto file = base.mId.mContentFile;
        ESM4::Faction faction{};
        faction.mId = {0xd00, file}; faction.mFormKey = key(0xd00); faction.mFactionFlags = 0;
        store.getWritable<ESM4::Faction>().insertStatic(faction, faction.mFormKey);
        auto otherBase = base; otherBase.mId = {0xd01, file}; otherBase.mFormKey = key(0xd01);
        otherBase.mEditorId = "OtherActor";
        store.getWritable<ESM4::Npc>().insertStatic(otherBase, otherBase.mFormKey);
        for (unsigned id : {0xd02u, 0xd03u})
        {
            ESM4::ActorCharacter placed{};
            placed.mId = {id, file}; placed.mFormKey = key(id);
            placed.mBaseObj = id == 0xd02 ? base.mId : otherBase.mId;
            placed.mBaseKey = id == 0xd02 ? base.mFormKey : otherBase.mFormKey;
            store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
        }
        ObScript::RuntimeContext context; context.mSelf = f.mActor.getCellRef().getFormKey();
        const ObScript::Value fact = ObScript::ReferenceValue{faction.mFormKey, {}};
        const auto checkRank = [&](int rank) {
            EXPECT_EQ(MWWorld::Game::getFactionRank(world, context.mSelf, faction.mFormKey), rank);
            EXPECT_EQ(MWWorld::Game::getFactionRank(world, key(0xd02), faction.mFormKey), rank);
            EXPECT_EQ(MWWorld::Game::getFactionRank(world, key(0xd03), faction.mFormKey), -1);
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetFactionRank", {}, {fact}, context, {})), rank);
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetInFaction", {}, {fact}, context, {})), rank != -1);
            // The fixture player uses this NPC base. Query from a different
            // actor with no membership to distinguish player and subject.
            const ObScript::Value unrelated = ObScript::ReferenceValue{key(0xd03), {}};
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetInFaction", unrelated, {fact}, context, {})), 0);
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetPCInFaction", unrelated, {fact}, context, {})), rank != -1);
            ESM4::PackageCondition condition{};
            condition.mFunction = 73; condition.mParameter1.mReferenceKey = faction.mFormKey;
            condition.mOperator = ESM4::ConditionOperator::Equal; condition.mComparisonValue = rank;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
                std::span(&condition, 1)), ESM4::ConditionResult::True);
            condition.mFunction = 71; condition.mComparisonValue = rank != -1;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
                std::span(&condition, 1)), ESM4::ConditionResult::True);
        };
        checkRank(-1);
        scripts.call("SetFactionRank", {}, {fact, std::int64_t{1}}, context, {});
        checkRank(1);
        EXPECT_EQ(f.mActor.getClass().getPrimaryFaction(f.mActor), ESM::RefId(faction.mId));
        EXPECT_EQ(f.mActor.getClass().getPrimaryFactionRank(f.mActor), 1);
        EXPECT_EQ(MWWorld::Game::getFactionRank(world, context.mSelf, existing.mFormKey), 2);
        EXPECT_EQ(store.search<ESM4::Npc>(base.mFormKey)->mFactions.size(), base.mFactions.size());
        const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, saved));
        scripts.call("SetFactionRank", {}, {fact, std::int64_t{-1}}, context, {});
        checkRank(-1);
        EXPECT_EQ(f.mActor.getClass().getPrimaryFaction(f.mActor), ESM::RefId(existing.mId));
        EXPECT_EQ(f.mActor.getClass().getPrimaryFactionRank(f.mActor), 2);
        ASSERT_TRUE(MWWorld::Game::setFactionRank(world, context.mSelf, existing.mFormKey, -1));
        EXPECT_TRUE(f.mActor.getClass().getPrimaryFaction(f.mActor).empty());
        EXPECT_EQ(f.mActor.getClass().getPrimaryFactionRank(f.mActor), -1);
        const auto empty = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        const auto* replacement = combat.getBaseFactions(base.mFormKey);
        ASSERT_TRUE(replacement); EXPECT_TRUE(replacement->empty());
        combat.restore(saved, store); checkRank(1);
        combat.restore(empty, store); checkRank(-1);
        // Absent -1 inserts the native signed byte; a second -1 removes it.
        scripts.call("SetFactionRank", {}, {fact, std::int64_t{-1}}, context, {});
        ASSERT_EQ(MWWorld::Game::getActorFactions(world, base.mFormKey).size(), 1);
        scripts.call("SetFactionRank", {}, {fact, std::int64_t{257}}, context, {});
        checkRank(1);
        const auto before = MWWorld::Game::captureRuntimeState(world).mNativeActorBases;
        EXPECT_THROW(scripts.call("SetFactionRank", {}, {ObScript::ReferenceValue{base.mFormKey, {}},
            std::int64_t{1}}, context, {}), ObScript::RuntimeError);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).mNativeActorBases, before);
        auto bad = saved;
        bad.mNativeActorBases.front().mFactions->front().mFaction = base.mFormKey;
        EXPECT_THROW(MWWorld::Game::prepareSaveState(world, bad), std::exception);
    }
}

TEST(OblivionDialogueMenu, ScriptGetPCExpelledReadsPlayerFactionState)
{
    for (bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        ESM4::Faction faction{};
        faction.mId = {0xd00, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile};
        faction.mFormKey = key(0xd00);
        world.getStore().getWritable<ESM4::Faction>().insertStatic(faction, faction.mFormKey);

        auto& scripts = *MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const ObScript::Value fact = ObScript::ReferenceValue{faction.mFormKey, {}};
        const auto expelled = [&] {
            return ObScript::asInteger(scripts.call("GetPCExpelled", {}, {fact}, context, {}));
        };
        const auto player = world.getPlayerPtr();
        auto& stats = player.getClass().getNpcStats(player);
        const ESM::RefId factionId(faction.mId);

        EXPECT_EQ(expelled(), 0);
        stats.expell(factionId, false);
        EXPECT_EQ(expelled(), 0);
        scripts.call("SetPCExpelled", {}, {fact, std::int64_t(1)}, context, {});
        EXPECT_EQ(expelled(), 1);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetPCExpelled", {},
            {ObScript::ReferenceValue{key(0xd01), {}}}, context, {})), 0);
        stats.clearExpelled(factionId);
        EXPECT_EQ(expelled(), 1);
        scripts.call("SetPCExpelled", {}, {fact, std::int64_t(0)}, context, {});
        EXPECT_EQ(expelled(), 0);
    }
}

TEST(OblivionDialogueMenu, AddedPluginRebindsQuestAndDialogueResultsWithoutReplayingThem)
{
    const auto stage = [](unsigned number, const std::string& source) {
        return sub(ESM::fourCC("INDX"), bytes(number)) + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("SCTX"), source);
    };
    const auto quest = [](const std::string& stages) {
        return record(ESM4::REC_QUST, 0x910, sub(ESM::fourCC("EDID"), std::string("OtherQuest") + '\0')
            + sub(ESM::fourCC("DATA"), std::string{char(1), char(50)}) + stages);
    };
    MenuFixture f(0, false, {}, false, quest(stage(10, "setstage MenuQuest 30\n")));
    auto& world = f.mFixture.mWorld;
    auto& original = *MWWorld::scriptHost(world);
    original.dispatchDialogueResult(key(0x902), 0, f.mActor);
    original.setStage(key(0x910), 10);
    ASSERT_EQ(f.stage(), 30);
    ESM4::RuntimeState saved;
    original.capture(saved);
    saved.mContent.push_back({ "headless.esm", {} });
    ASSERT_EQ(saved.mScriptInstances.size(), 2u);

    const auto patch = record(ESM4::REC_TES4, 0,
        sub(ESM::fourCC("HEDR"), bytes(1.f) + bytes(2u) + bytes(0x1000u))
        + sub(ESM::fourCC("MAST"), std::string("headless.esm") + '\0')
        + sub(ESM::fourCC("DATA"), std::string(8, '\0')))
        + quest(stage(10, "setstage MenuQuest 40\n") + stage(11, "setstage MenuQuest 50\n"))
        + group(0x901, response(0x902, 0, 0x903));
    auto stream = std::make_unique<std::stringstream>(patch, std::ios::in | std::ios::binary);
    ESM4::Reader reader(std::move(stream), "patch.esp", nullptr, nullptr, true);
    reader.setModIndex(1);
    reader.updateModIndices({ { "headless.esm", 0 }, { "patch.esp", 1 } });
    world.getStore().loadESM4(reader, nullptr);
    MWWorld::OblivionScriptManager current(world, world.getStore(), { "headless.esm", "patch.esp" });
    current.restore(saved);
    ESM4::RuntimeState after;
    current.capture(after);
    EXPECT_EQ(after.mScriptEventSequence, saved.mScriptEventSequence);
    EXPECT_EQ(after.mQuests, saved.mQuests);
    ASSERT_EQ(after.mScriptInstances.size(), 2u);
    for (const auto& instance : after.mScriptInstances)
        EXPECT_NE(instance.mUnit.find("@patch.esp/"), std::string::npos);
    after.mContent = saved.mContent;
    after.mContent.push_back({ "patch.esp", {} });
    EXPECT_NO_THROW(current.restore(after));

    auto invalid = saved;
    invalid.mContent = after.mContent; // The old unit was already superseded when saving.
    EXPECT_THROW(current.restore(invalid), std::invalid_argument);
    invalid = saved;
    invalid.mScriptInstances.front().mContext = key(0x123);
    EXPECT_THROW(current.restore(invalid), std::invalid_argument);
    invalid = saved;
    invalid.mScriptInstances.front().mContext = key(0x910);
    invalid.mScriptInstances.front().mUnit = key(0x910).serialize()
        + "@headless.esm/quest-result/stage=11/entry=0/unit=1"; // Only exists in the patch.
    EXPECT_THROW(current.restore(invalid), std::invalid_argument);
    ESM4::RuntimeState unchanged;
    current.capture(unchanged);
    EXPECT_EQ(unchanged.mScriptInstances, after.mScriptInstances);
    EXPECT_EQ(unchanged.mQuests, after.mQuests);
}

TEST(OblivionDialogueMenu, ActualLoaderResolvesChoicesAfterResultsAndRejectsStaleCallbacks)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        Callback callback;
        const auto* loaded = f.mFixture.mWorld.getStore().search<ESM4::DialogInfo>(key(0x902));
        ASSERT_NE(loaded, nullptr);
        EXPECT_EQ(loaded->mChoiceTopics, (std::vector<ESM::FormKey>{key(0x903), key(0x905)}));
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(callback.mResponses, (std::vector<std::string>{"First response", "Second response"}));
        EXPECT_EQ(f.stage(), 20);
        EXPECT_TRUE(f.mMenu.isInChoice());
        ASSERT_EQ(f.mMenu.getChoices().size(), 1u);
        EXPECT_EQ(f.mMenu.getChoices()[0].first, "Continue through the passage");
        const int answer = f.mMenu.getChoices()[0].second;
        f.mMenu.questionAnswered(answer, &callback);
        EXPECT_EQ(f.stage(), 30);
        EXPECT_TRUE(f.mMenu.isGoodbye());
        EXPECT_FALSE(f.mMenu.isInChoice());
        EXPECT_TRUE(f.mMenu.getChoices().empty());
        EXPECT_EQ(callback.mResponses.size(), 3u);
        const auto sequence = f.sequence();
        f.mMenu.questionAnswered(answer, &callback);
        EXPECT_EQ(callback.mResponses.size(), 3u);
        EXPECT_EQ(f.stage(), 30);
        EXPECT_EQ(f.sequence(), sequence);
        const auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
        EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(0x902)));
        EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(0x904)));
        EXPECT_FALSE(scripts->hasSpokenDialogueInfo(key(0x906)));
        f.mMenu.goodbyeSelected();
        EXPECT_FALSE(f.mMenu.startDialogue(f.mActor, &callback)); // SayOnce owns root history.
    }
}

TEST(OblivionDialogueMenu, RetainsActualPendingChoicesAndDoesNotReuseIdsAcrossMenus)
{
    MenuFixture f(0);
    Callback callback;
    ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
    const auto choices = f.mMenu.getChoices();
    ASSERT_EQ(choices.size(), 1u);
    auto retained = f.mMenu.retainRuntime();
    EXPECT_THROW(f.mMenu.questionAnswered(choices[0].second, &callback), std::logic_error);
    EXPECT_EQ(f.stage(), 20);
    ASSERT_TRUE(retained.detach());
    EXPECT_TRUE(f.mMenu.getChoices().empty());
    EXPECT_FALSE(f.mMenu.isInChoice());
    ASSERT_TRUE(retained.restore());
    EXPECT_EQ(f.mMenu.getChoices(), choices);
    f.mMenu.questionAnswered(choices[0].second, &callback);
    EXPECT_EQ(f.stage(), 30);
    f.mMenu.goodbyeSelected();
    // Start a separate fixture quest run without resetting the menu's ID
    // allocator. Native SetStage cannot rewind a completed stage30 to20.
    auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
    ESM4::RuntimeState reset;
    scripts->capture(reset);
    for (auto& quest : reset.mQuests)
        if (quest.mQuest == key(0x900)) { quest.mStage = 0; quest.mCompletedStages.clear(); }
    scripts->restore(reset);
    ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
    ASSERT_EQ(f.mMenu.getChoices().size(), 1u);
    const int next = f.mMenu.getChoices()[0].second;
    EXPECT_NE(next, choices[0].second);
    const auto count = callback.mResponses.size();
    const auto sequence = f.sequence();
    f.mMenu.questionAnswered(choices[0].second, &callback);
    EXPECT_EQ(f.stage(), 20);
    EXPECT_EQ(callback.mResponses.size(), count);
    EXPECT_EQ(f.sequence(), sequence);
    f.mMenu.questionAnswered(next, &callback);
    EXPECT_EQ(f.stage(), 30);
}

TEST(OblivionDialogueMenu, CallbackClearCannotContinueOrRunANonImmediateResult)
{
    MenuFixture f;
    Callback callback;
    callback.mObserver = [&] { f.mMenu.clear(); };
    EXPECT_FALSE(f.mMenu.startDialogue(f.mActor, &callback));
    EXPECT_EQ(f.stage(), 0);
    EXPECT_FALSE(MWWorld::scriptHost(f.mFixture.mWorld)->hasSpokenDialogueInfo(key(0x902)));
    EXPECT_TRUE(f.mMenu.getChoices().empty());
    callback.mObserver = {};
    EXPECT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
    EXPECT_EQ(f.stage(), 20);
}

TEST(OblivionDialogueMenu, ImmediateAndResponseResultsExecuteAtTheirOwnPresentationBoundary)
{
    for (const bool immediate : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce | (immediate ? ESM4::INFO_RunImmediately : 0));
        Callback callback;
        callback.mObserver = [&] { EXPECT_EQ(f.stage(), immediate ? 20 : 0); };
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(f.stage(), 20);
        EXPECT_TRUE(MWWorld::scriptHost(f.mFixture.mWorld)->hasSpokenDialogueInfo(key(0x902)));
    }
}

TEST(OblivionDialogueMenu, PlayerSexConditionUsesCurrentPlayerInsteadOfSpeaker)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    for (const bool male : {true, false, true})
    {
        auto base = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        base.setIsMale(male);
        auto prepared = world.getStore().preparePlayerRecord(base);
        world.getPlayer().set(prepared.commit());
        for (const int sex : {0, 1, 2})
        {
            ESM4::PackageCondition condition{};
            condition.mFunction = 131;
            condition.mParameter1.mNumber = sex;
            condition.mOperator = ESM4::ConditionOperator::Equal;
            condition.mComparisonValue = 1;
            EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, {}, std::span(&condition, 1)),
                sex == (male ? 0 : 1) ? ESM4::ConditionResult::True : ESM4::ConditionResult::False);
        }
    }
}

TEST(OblivionDialogueMenu, SameSexUsesOppositeOrExplicitActorAndCurrentPlayerSex)
{
    for (const bool shifted : {false, true})
        for (const bool female : {false, true})
        {
            MenuFixture f(ESM4::INFO_SayOnce, shifted);
            auto& world = f.mFixture.mWorld;
            auto& ai = *MWMechanics::packageService(world);
            auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
            npc.mBaseConfig.tes4.flags = (npc.mBaseConfig.tes4.flags & ~ESM4::Npc::TES4_Female)
                | (female ? ESM4::Npc::TES4_Female : 0);
            world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            ASSERT_EQ(f.mActor.get<ESM4::Npc>()->mBase, world.getStore().search<ESM4::Npc>(key(0x800)));
            ESM4::PackageCondition condition{};
            condition.mFunction = 44;
            condition.mOperator = ESM4::ConditionOperator::Equal;
            condition.mComparisonValue = 1;
            condition.mParameter1.mIsFormId = true;
            const auto query = [&](const MWWorld::Ptr& listener) {
                return ai.evaluateDialogueConditions(f.mActor, listener, std::span(&condition, 1));
            };
            for (const bool playerFemale : {false, true, false})
            {
                auto base = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
                base.setIsMale(!playerFemale);
                auto prepared = world.getStore().preparePlayerRecord(base);
                world.getPlayer().set(prepared.commit());
                const auto expected = female == playerFemale ? ESM4::ConditionResult::True
                                                            : ESM4::ConditionResult::False;
                for (const bool runOnTarget : {false, true})
                {
                    condition.mRunOnTarget = runOnTarget;
                    condition.mParameter1.mReferenceKey = {};
                    EXPECT_EQ(query(world.getPlayerPtr()), expected);
                    condition.mParameter1.mReferenceKey = key(0xa00);
                    EXPECT_EQ(query(world.getPlayerPtr()), runOnTarget ? expected : ESM4::ConditionResult::True);
                }
                condition.mRunOnTarget = false;
                condition.mParameter1.mReferenceKey = {};
                EXPECT_EQ(query({}), ESM4::ConditionResult::False);
                condition.mParameter1.mReferenceKey = key(0xdead);
                EXPECT_EQ(query(world.getPlayerPtr()), ESM4::ConditionResult::False);
            }
        }
}

TEST(OblivionDialogueMenu, SameRaceUsesCanonicalIdentityAndCurrentPlayerRace)
{
    for (const bool shifted : {false, true})
        for (const bool nullRace : {false, true})
        {
            MenuFixture f(ESM4::INFO_SayOnce, shifted);
            auto& world = f.mFixture.mWorld;
            auto& ai = *MWMechanics::packageService(world);
            auto& store = world.getStore();
            auto other = *store.search<ESM4::Race>(key(0x810));
            other.mId.mIndex = 0x811; // Same name/data, different native race identity.
            store.getWritable<ESM4::Race>().insertStatic(other, key(0x811));
            auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
            if (nullRace) npc.mRace = {};
            store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            ESM4::PackageCondition condition{};
            condition.mFunction = 43;
            condition.mOperator = ESM4::ConditionOperator::Equal;
            condition.mComparisonValue = 1;
            condition.mParameter1.mIsFormId = true;
            for (const unsigned id : {0x810u, 0x811u, 0x810u, 0u})
            {
                auto base = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
                base.mRace = id ? ESM::RefId(ESM::FormId{id, npc.mId.mContentFile}) : ESM::RefId{};
                auto prepared = store.preparePlayerRecord(base);
                world.getPlayer().set(prepared.commit());
                const auto expected = id == (nullRace ? 0u : 0x810u) ? ESM4::ConditionResult::True
                                                                    : ESM4::ConditionResult::False;
                for (const bool runOnTarget : {false, true})
                {
                    condition.mRunOnTarget = runOnTarget;
                    condition.mParameter1.mReferenceKey = {};
                    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
                        std::span(&condition, 1)), expected);
                    condition.mParameter1.mReferenceKey = key(0xa00);
                    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
                        std::span(&condition, 1)), runOnTarget ? expected : ESM4::ConditionResult::True);
                }
            }
        }
}

TEST(OblivionDialogueMenu, InvestmentChangesTheShopLimitAndTheDialogueConditionAcrossRestore)
{
    MenuFixture f(0, true);
    auto& world = f.mFixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    const auto actor = f.mActor.getCellRef().getFormKey();
    const auto base = f.mActor.get<ESM4::Npc>()->mBase->mBaseConfig.tes4.barterGold;
    const auto run = Oblivion::consoleRules().mExecute;
    ESM4::PackageCondition condition{};
    condition.mFunction = 305; // GetInvestmentGold == 0 on Invest
    condition.mOperator = ESM4::ConditionOperator::Equal;
    const auto check = [&](int amount) {
        EXPECT_EQ(MWWorld::merchantInvestment(world, actor), amount);
        EXPECT_EQ(MWWorld::merchantBudget(world, f.mActor), base + amount);
        EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
            amount == 0 ? ESM4::ConditionResult::True : ESM4::ConditionResult::False);
        EXPECT_EQ(run("getinvestmentgold", f.mActor), "GetInvestmentGold >> " + std::to_string(amount) + ".00");
        // The Invest reply owns these changes, not the SetInvestmentGold command.
        EXPECT_EQ(run("getpcmiscstat 16", f.mActor), "GetPCMiscStat >> 0.00");
        EXPECT_EQ(run("player.getitemcount f", f.mActor), "GetItemCount >> 0.00");
    };
    check(0);
    const auto before = MWWorld::Game::captureRuntimeState(world);
    ASSERT_EQ(run("setinvestmentgold 500", f.mActor), "");
    check(500);
    const auto after = MWWorld::Game::captureRuntimeState(world);
    ASSERT_EQ(run("setinvestmentgold 230", f.mActor), "");
    check(230);
    ASSERT_EQ(run("setinvestmentgold 0", f.mActor), "");
    check(0);
    TestingOpenMW::readNativeSnapshot(f.mFixture, after);
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    check(500);
    TestingOpenMW::readNativeSnapshot(f.mFixture, before);
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    check(0);
}

TEST(OblivionDialogueMenu, DamagedItemsDiscountOnlyTheNoviceSaleAndNeverTheBuyback)
{
    MenuFixture f(0, true);
    MWClass::Weapon::registerSelf();
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    ESM4::Weapon native{};
    native.mId = {0xe76, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile};
    native.mData.health = 200;
    store.getWritable<ESM4::Weapon>().insertStatic(native, key(0xe76));
    ESM::Weapon weapon;
    weapon.blank();
    weapon.mId = ESM::RefId(native.mId);
    weapon.mData.mType = ESM::Weapon::BluntOneHand;
    weapon.mData.mHealth = 200;
    weapon.mData.mValue = 120;
    store.insertStatic(weapon);
    MWWorld::ManualRef ref(store, weapon.mId);
    auto item = ref.getPtr();
    item.getCellRef().setNativeItemCondition(50);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_EQ(run("player.setav mercantile 24", f.mActor), "");
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, true), 120);
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, false), 30);
    ASSERT_EQ(run("player.setav mercantile 25", f.mActor), "");
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, true), 120);
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, false), 120);
    ASSERT_EQ(run("player.setav mercantile 100", f.mActor), "");
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, true), 120);
    EXPECT_EQ(MWWorld::oblivionTradeValue(world, item, false), 120);
    EXPECT_EQ(item.getCellRef().getNativeItemCondition(), 50);
}

TEST(OblivionDialogueMenu, JourneymanMercantileExpandsOnlyExistingMerchants)
{
    MenuFixture f(0, true);
    auto merchant = *f.mActor.get<ESM4::Npc>()->mBase;
    merchant.mIsTES4 = true;
    merchant.mAIData.aiFlags = ESM::NPC::Ingredients | ESM::NPC::Training;
    ESM4::ActorCharacter placed{};
    MWWorld::LiveCellRef<ESM4::Npc> reference(placed, &merchant);
    const MWWorld::Ptr actor(&reference, f.mActor.getCell());
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_EQ(run("player.setav mercantile 49", f.mActor), "");
    EXPECT_EQ(actor.getClass().getServices(actor), ESM::NPC::Ingredients);
    ASSERT_EQ(run("player.setav mercantile 50", f.mActor), "");
    EXPECT_EQ(actor.getClass().getServices(actor), ESM::NPC::AllItems);
    merchant.mAIData.aiFlags = ESM::NPC::Training | ESM::NPC::Spells;
    EXPECT_EQ(actor.getClass().getServices(actor), 0);
}

TEST(OblivionDialogueMenu, MasterBarterBonusUsesTheInstalledSettingWithoutChangingTheInvestment)
{
    const std::string setting = "iPerkExtraBarterGoldMaster";
    MenuFixture f(0, true, {}, false, record(ESM4::REC_GMST, 0xe55,
        sub(ESM::fourCC("EDID"), setting + '\0') + sub(ESM::fourCC("DATA"), bytes(std::int32_t{371}))));
    auto& world = f.mFixture.mWorld;
    const auto run = Oblivion::consoleRules().mExecute;
    const int base = f.mActor.get<ESM4::Npc>()->mBase->mBaseConfig.tes4.barterGold;
    auto& ai = *MWMechanics::packageService(world);
    const auto check = [&](int extra) {
        const int limit = base + 500 + extra;
        EXPECT_EQ(MWWorld::merchantBudget(world, f.mActor), limit);
        EXPECT_EQ(run("getbartergold", f.mActor), "GetBarterGold >> " + std::to_string(limit) + ".00");
        EXPECT_EQ(run("getinvestmentgold", f.mActor), "GetInvestmentGold >> 500.00");
        ESM4::PackageCondition condition{};
        condition.mFunction = ESM4::FUN_GetBarterGold;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mComparisonValue = limit;
        EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
            ESM4::ConditionResult::True);
    };
    ASSERT_EQ(run("setinvestmentgold 500", f.mActor), "");
    ASSERT_EQ(run("player.setav mercantile 99", f.mActor), "");
    check(0);
    ASSERT_EQ(run("player.setav mercantile 100", f.mActor), "");
    check(371);
    ASSERT_EQ(run("player.setav mercantile 75", f.mActor), "");
    check(0);
}

TEST(OblivionDialogueMenu, SavingWithoutALiveSpeakerKeepsTheShopAndHeardReplies)
{
    MenuFixture f(0, true);
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    ASSERT_EQ(Oblivion::consoleRules().mExecute("setinvestmentgold 10", f.mActor), "");
    auto* active = MWWorld::activeSnapshot(world);
    ASSERT_NE(active, nullptr);
    const auto heard = std::string(ESM4::HeardDialoguePrefix) + key(0x904).serialize();
    const auto stage = [&](unsigned id, const std::string& tag, ESM4::RuntimeValue value) {
        auto cold = *store.search<ESM4::ActorCharacter>(key(0xa00));
        cold.mId = { id, cold.mId.mContentFile };
        cold.mFormKey = key(id);
        store.getWritable<ESM4::ActorCharacter>().insertStatic(cold, cold.mFormKey);
        ASSERT_TRUE(world.getWorldModel().getPtr(cold.mId).isEmpty());
        auto& ref = active->mReferences.emplace_back();
        ref.mKey = cold.mFormKey;
        ref.mBase = cold.mBaseKey;
        ref.mCell = cold.mParentKey;
        ref.mCustomState.emplace(tag, value);
    };
    stage(0xe51, MWWorld::InvestmentGoldKey, std::int64_t{500});
    stage(0xe52, "native.dialogue.talked_to_player", true);
    stage(0xe53, heard, true);
    const auto state = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    for (const auto& ref : active->mReferences)
        if (ref.mKey == key(0xe51) || ref.mKey == key(0xe52) || ref.mKey == key(0xe53))
        {
            const auto found = std::ranges::find(state.mReferences, ref.mKey, &ESM4::RuntimeReferenceState::mKey);
            ASSERT_NE(found, state.mReferences.end()) << ref.mKey.serialize();
            EXPECT_EQ(found->mCustomState, ref.mCustomState);
        }
}

TEST(OblivionDialogueMenu, ActivePackageControlsTheServiceConditionAndConsoleQuery)
{
    MenuFixture f(0, true);
    auto& world = f.mFixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    auto& store = world.getStore();
    const auto actor = f.mActor.getCellRef().getFormKey();
    ESM4::PackageCondition condition{};
    condition.mFunction = 255; // GetOffersServicesNow
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = 1;
    const auto check = [&](bool open) {
        EXPECT_EQ(ai.offersServicesNow(actor), open);
        EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
            open ? ESM4::ConditionResult::True : ESM4::ConditionResult::False);
        EXPECT_EQ(Oblivion::consoleRules().mExecute("getoffersservicesnow", f.mActor),
            open ? "GetOffersServicesNow >> 1.00" : "GetOffersServicesNow >> 0.00");
    };
    ESM4::AIPackage shift{};
    shift.mId = { 0xe51, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile };
    shift.mFormKey = key(0xe51);
    shift.mPackageType = ESM4::AIPackageType::Wander;
    shift.mLocationData.mKind = ESM4::PackageLocationKind::EditorLocation;
    shift.mLocationData.mRadius = 128;
    shift.mPackageFlags = ESM4::decodePackageFlags(1);
    store.getWritable<ESM4::AIPackage>().insertStatic(shift, shift.mFormKey);
    auto meal = shift;
    meal.mId = { 0xe52, shift.mId.mContentFile };
    meal.mFormKey = key(0xe52);
    meal.mPackageFlags = ESM4::decodePackageFlags(0);
    store.getWritable<ESM4::AIPackage>().insertStatic(meal, meal.mFormKey);
    check(false);
    ASSERT_TRUE(ai.addScriptPackage(f.mActor, shift.mFormKey));
    check(true);
    ASSERT_TRUE(ai.addScriptPackage(f.mActor, meal.mFormKey));
    check(false);
    ASSERT_TRUE(ai.addScriptPackage(f.mActor, shift.mFormKey));
    check(true);
}

TEST(OblivionDialogueMenu, UnloadedNpcPairConditionsReadCurrentPlayerWithoutMaterializingSpeaker)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto& ai = *MWMechanics::packageService(world);
    ESM4::AIPackage package{};
    package.mId = {0xe51, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile};
    package.mFormKey = key(0xe51);
    package.mPackageType = ESM4::AIPackageType::Wander;
    ESM4::PackageCondition condition{};
    condition.mFunction = 44;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = 1;
    condition.mParameter1.mIsFormId = true;
    package.mCanonicalConditions = {condition};
    store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
    auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
    npc.mAIPackageKeys = {package.mFormKey};
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    ESM4::ActorCharacter cold{};
    cold.mId = {0xe52, npc.mId.mContentFile};
    cold.mFormKey = key(0xe52);
    cold.mBaseObj = npc.mId;
    cold.mBaseKey = key(0x800);
    cold.mParent = f.mActor.getCell()->getCell()->getId();
    cold.mParentKey = ESM::FormKeyResolver(world.getContentFiles()).toFormKey(
        *cold.mParent.getIf<ESM::FormId>());
    store.getWritable<ESM4::ActorCharacter>().insertStatic(cold, cold.mFormKey);
    auto saved = MWWorld::Game::captureRuntimeState(world);
    ESM4::RuntimeActorAiState actor;
    actor.mActor = cold.mFormKey;
    actor.mBase = cold.mBaseKey;
    actor.mCell = actor.mLastValidCell = cold.mParentKey;
    actor.mTarget = ESM::FormKey::dynamic("player", 1);
    actor.mTier = ESM4::ProcessTier::Low;
    saved.mActorAi = {actor};
    const bool female = (npc.mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0;
    auto other = *store.search<ESM4::Race>(key(0x810));
    other.mId.mIndex = 0x811;
    store.getWritable<ESM4::Race>().insertStatic(other, key(0x811));
    for (const unsigned function : {43u, 44u})
        for (const bool runOnTarget : {false, true})
            for (const bool matches : {true, false, true})
            {
                condition.mFunction = function;
                condition.mRunOnTarget = runOnTarget;
                package.mCanonicalConditions = {condition};
                store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
                auto base = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
                base.setIsMale(!(matches ? female : !female));
                base.mRace = ESM::RefId(matches ? npc.mRace : other.mId);
                auto prepared = store.preparePlayerRecord(base);
                world.getPlayer().set(prepared.commit());
                ASSERT_NO_THROW(ai.restore(saved));
                ai.updateUnloaded(.5f);
                const auto* selected = ai.state(cold.mFormKey);
                ASSERT_TRUE(selected);
                EXPECT_EQ(selected->mConditionResult, matches ? ESM4::ConditionResult::True
                                                             : ESM4::ConditionResult::False);
                EXPECT_TRUE(world.getWorldModel().getPtr(cold.mId).isEmpty());
            }
}

TEST(OblivionDialogueMenu, PlayerBirthsignConditionTracksCurrentCanonicalChoice)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    for (const unsigned id : {0x910u, 0x911u})
    {
        ESM4::BirthSign sign{};
        sign.mId = {id, 0};
        world.getStore().getWritable<ESM4::BirthSign>().insertStatic(sign, key(id));
    }
    const auto query = [&](unsigned expected) {
        ESM4::PackageCondition condition{};
        condition.mFunction = 224;
        condition.mParameter1.mIsFormId = true;
        condition.mParameter1.mReferenceKey = key(expected);
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mComparisonValue = 1;
        return MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor, {}, std::span(&condition, 1));
    };
    world.getPlayer().setBirthSign({});
    EXPECT_EQ(query(0x910), ESM4::ConditionResult::False);
    for (const unsigned id : {0x910u, 0x911u, 0x910u})
    {
        world.getPlayer().setBirthSign(ESM::RefId(ESM::FormId{id, 0}));
        EXPECT_EQ(query(id), ESM4::ConditionResult::True);
        EXPECT_EQ(query(id == 0x910 ? 0x911 : 0x910), ESM4::ConditionResult::False);
        EXPECT_EQ(query(0x912), ESM4::ConditionResult::False);
    }
}

TEST(OblivionDialogueMenu, TurnArrestConditionAndCommandConsumeTheSameOneShotSignal)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& combat = *MWMechanics::combatService(world);
    auto& ai = *MWMechanics::packageService(world);
    ESM4::PackageCondition condition{};
    condition.mFunction = 329;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = 1;
    const auto query = [&] { return ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(),
        std::span(&condition, 1)); };
    EXPECT_EQ(query(), ESM4::ConditionResult::False);
    combat.requestTurnArrest();
    combat.beginScriptActorFrame(); // This global is not the per-frame SceneIsComplex flag.
    EXPECT_EQ(query(), ESM4::ConditionResult::True);
    EXPECT_EQ(query(), ESM4::ConditionResult::False);
    auto* scripts = MWWorld::scriptHost(world);
    ObScript::RuntimeContext context;
    context.mSelf = f.mActor.getCellRef().getFormKey();
    combat.requestTurnArrest();
    EXPECT_EQ(ObScript::asInteger(scripts->call("IsTurnArrest", {}, {}, context, {})), 1);
    EXPECT_EQ(query(), ESM4::ConditionResult::False);
    combat.requestTurnArrest();
    auto copy = combat;
    EXPECT_TRUE(copy.consumeTurnArrest());
    EXPECT_TRUE(combat.consumeTurnArrest());
    combat.requestTurnArrest();
    combat.clear();
    EXPECT_FALSE(combat.consumeTurnArrest());
}

TEST(OblivionDialogueMenu, CrimeGoldQueriesUseSubjectLegalBountyAndLiveInventoryWithoutSpending)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& combat = *MWMechanics::combatService(world);
    auto& inventory = f.mActor.getClass().getContainerStore(f.mActor);
    auto* scripts = MWWorld::scriptHost(world);
    ObScript::RuntimeContext context;
    context.mSelf = f.mActor.getCellRef().getFormKey();
    const auto check = [&](float storedBounty, double expectedBounty, bool canPay) {
        auto values = *combat.findActorValues(context.mSelf);
        values.mBounty = ESM4::CrimeBountyState{storedBounty, 0.f};
        // Legal bounty is independently owned, not the generic AV modifier view.
        values.mValues[37].mModifiers = {.5f, -3.25f, -.25f};
        combat.publishNonPlayerValues(f.mActor, values);
        for (const int function : {116, 127})
        {
            ESM4::PackageCondition condition{};
            condition.mFunction = function;
            condition.mOperator = ESM4::ConditionOperator::Equal;
            condition.mComparisonValue = function == 116 ? expectedBounty : double(canPay);
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
                f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
        }
        EXPECT_DOUBLE_EQ(ObScript::asNumber(scripts->call("GetCrimeGold", {}, {}, context, {})), expectedBounty);
        EXPECT_EQ(ObScript::asInteger(scripts->call("CanPayCrimeGold", {}, {}, context, {})), canPay);
        EXPECT_EQ(combat.crimeBounty(context.mSelf), expectedBounty);
    };
    check(0, 0, true); // Equality at zero rejects the shipped cannot-pay greeting.
    check(.25f, 1, false); // Native legal query rounds a positive sub-one bounty up.
    inventory.add(MWWorld::ContainerStore::sGoldId, 5, false);
    check(5, 5, true);
    check(5.5f, 5.5, false);
    check(4.5f, 4.5, true);
    EXPECT_EQ(inventory.count(MWWorld::ContainerStore::sGoldId), 5);
}

TEST(OblivionDialogueMenu, CrimeKnownReadsTheCallingActorAndSurvivesRuntimeRestore)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& combat = *MWMechanics::combatService(world);
    auto& scripts = *MWWorld::scriptHost(world);
    const auto player = ESM::FormKey::dynamic("player", 1);
    const auto victim = f.mActor.getCellRef().getFormKey();
    ESM4::CrimeRequest request;
    request.mPerpetrator = player;
    request.mVictim = victim;
    request.mCell = f.mActor.getCell()->getCell()->getEsm4().mFormKey;
    request.mOffense = ESM4::CrimeOffense::Assault;
    ESM4::CrimeOutcome outcome;
    outcome.mReportPhase = ESM4::CrimeReportPhase::Resolved;
    outcome.mWitnesses = {{victim, true, false}};
    outcome.mConsequencesCommitted = true;
    const auto knows = [&](const ESM::FormKey& caller, ESM4::CrimeOffense offense) {
        ObScript::RuntimeContext context;
        context.mSelf = caller;
        return ObScript::asInteger(scripts.call("GetCrimeKnown", {}, {static_cast<std::int64_t>(offense),
            ObScript::ReferenceValue{player, {}}, ObScript::ReferenceValue{victim, {}}}, context, {}));
    };

    EXPECT_EQ(knows(victim, request.mOffense), 0);
    combat.recordObservedCrime(request, outcome);
    EXPECT_EQ(knows(victim, request.mOffense), 1);
    EXPECT_EQ(knows(player, request.mOffense), 0);
    EXPECT_EQ(knows(victim, ESM4::CrimeOffense::Murder), 0);
    EXPECT_EQ(combat.crimeBounty(player), 0);

    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto restored = ESM4::RuntimeState::deserializeBinary(saved.serializeBinary());
    combat.restore(restored);
    ASSERT_EQ(combat.crimeContracts().mIncidents.size(), 1);
    EXPECT_EQ(knows(victim, request.mOffense), 1);
    EXPECT_FALSE(combat.crimeContracts().hasUnresolvedIncidents());
}

TEST(OblivionDialogueMenu, GuardConditionReadsNativeClassFlagRatherThanActorName)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    const auto* base = world.getStore().search<ESM4::Npc>(key(0x800));
    const auto npc = *base;
    ESM4::Class cls{};
    cls.mId = {0x811, npc.mId.mContentFile};
    for (const unsigned flags : {0u, 1u, 2u, 3u, 4u})
    {
        cls.mData.mFlags = flags;
        world.getStore().getWritable<ESM4::Class>().insertStatic(cls, key(0x811));
        auto replacement = npc;
        replacement.mClass = cls.mId;
        replacement.mFullName = "Definitely a Guard";
        world.getStore().getWritable<ESM4::Npc>().insertStatic(replacement, key(0x800));
        ESM4::PackageCondition condition{};
        condition.mFunction = 125;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mComparisonValue = (flags & 2u) ? 1 : 0;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
    }
}

TEST(OblivionDialogueMenu, AbsentTrespassPackageRejectsWarningGreetings)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        ESM4::PackageCondition condition{};
        condition.mFunction = 144;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        // Original warning count is owned by a transient package, not by
        // ownership classification or the currently selected authored PACK.
        for (const int level : {-1, 0, 1, 2})
        {
            condition.mComparisonValue = level;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
                f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
                level == -1 ? ESM4::ConditionResult::True : ESM4::ConditionResult::False);
        }
    }
}

TEST(OblivionPlayerStatistics, MidnightAndCalendarRestoreAreDifferentEvents)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    auto& combat = *MWMechanics::combatService(world);
    const auto& scripts = *MWWorld::scriptHost(world);
    const auto advance = MWWorld::Game::contentSetup().mAfterGlobals;
    ASSERT_NE(advance, nullptr);
    advance(world, 2);
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DaysAsVampire), 0u);
    const auto setVampirism = [&](float amount) {
        auto values = *combat.findActorValues(ESM::FormKey::dynamic("player", 1));
        values.mValues[ESM4::AV::Vampirism].mModifiers[1] = amount;
        combat.publishPlayerValues(world.getPlayer(), values,
            MWWorld::resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
    };
    setVampirism(25);
    advance(world, 1);
    advance(world, 2);
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DaysAsVampire), 3u);
    advance(world, 0);
    setVampirism(0);
    advance(world, 1);
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DaysAsVampire), 3u);
}

TEST(OblivionPlayerStatistics, ContractDiseaseOnlyOnceUntilCured)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    auto& scripts = *MWWorld::scriptHost(world);
    auto& store = world.getStore();
    const auto file = f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
    ESM4::EffectSetting drain{};
    drain.mId = {0xe20, file};
    drain.mFormKey = key(0xe20);
    drain.mEffectCode = ESM::fourCC("DRFA");
    drain.mFullName = "Drain Fatigue";
    drain.mData.emplace();
    drain.mData->mFlags = 0x1000077;
    drain.preparePassiveValueModifierDefinition(nullptr);
    store.getWritable<ESM4::EffectSetting>().insertStatic(drain, drain.mFormKey);
    ESM4::Spell disease{};
    disease.mId = {0xe00, file};
    disease.mFormKey = key(0xe00);
    disease.mData = ESM4::SpellData{ESM4::SpellData::Disease, 0, 0, 0, {}};
    disease.mEffects.push_back({*drain.mEffectCode, 5, 0, 0, 0, ESM4::AV::Fatigue, {}});
    store.getWritable<ESM4::Spell>().insertStatic(disease, disease.mFormKey);
    const std::vector<ObScript::Value> grant{ObScript::ReferenceValue{disease.mFormKey, {}}};
    ObScript::RuntimeContext context;
    context.mSelf = ESM::FormKey::dynamic("player", 1);
    scripts.call("AddSpell", {}, grant, context, {});
    scripts.call("AddSpell", {}, grant, context, {});
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DiseasesContracted), 1u);
    scripts.call("RemoveSpell", {}, grant, context, {});
    scripts.call("AddSpell", {}, grant, context, {});
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DiseasesContracted), 2u);
}

TEST(OblivionPlayerStatistics, ScriptedDiseaseOwnsAndRemovesBothAttributeDrains)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    auto& store = world.getStore();
    auto& scripts = *MWWorld::scriptHost(world);
    const auto file = f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
    ESM4::EffectSetting drain{};
    drain.mId = {0xe20, file};
    drain.mFormKey = key(0xe20);
    drain.mEffectCode = ESM::fourCC("DRAT");
    drain.mFullName = "Drain Attribute";
    drain.mData.emplace();
    drain.preparePassiveValueModifierDefinition(nullptr);
    store.getWritable<ESM4::EffectSetting>().insertStatic(drain, drain.mFormKey);
    ESM4::Spell disease{};
    disease.mId = {0xe00, file};
    disease.mFormKey = key(0xe00);
    disease.mData = ESM4::SpellData{ESM4::SpellData::Disease, 0, 0, 0, {}};
    disease.mEffects.push_back({*drain.mEffectCode, 20, 0, 0, 0, ESM4::AV::Intelligence, {}});
    disease.mEffects.push_back({*drain.mEffectCode, 20, 0, 0, 0, ESM4::AV::Agility, {}});
    store.getWritable<ESM4::Spell>().insertStatic(disease, disease.mFormKey);

    ObScript::RuntimeContext context;
    context.mSelf = ESM::FormKey::dynamic("player", 1);
    const std::vector<ObScript::Value> grant{ObScript::ReferenceValue{disease.mFormKey, {}}};
    const auto value = [&](int av) {
        return MWWorld::Game::getScriptActorValue(world, context.mSelf, av, false).value();
    };
    const auto intelligence = value(ESM4::AV::Intelligence);
    const auto agility = value(ESM4::AV::Agility);
    scripts.call("AddSpell", {}, grant, context, {});
    scripts.call("AddSpell", {}, grant, context, {});
    EXPECT_EQ(value(ESM4::AV::Intelligence), intelligence - 20);
    EXPECT_EQ(value(ESM4::AV::Agility), agility - 20);
    EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::DiseasesContracted), 1u);
    scripts.call("RemoveSpell", {}, grant, context, {});
    EXPECT_EQ(value(ESM4::AV::Intelligence), intelligence);
    EXPECT_EQ(value(ESM4::AV::Agility), agility);
}

TEST(OblivionPlayerStatistics, CreditOnlyThePlayersOwnKillAndConsumeItOnce)
{
    for (bool killedByPlayer : { false, true })
    {
        MenuFixture f;
        auto& world = f.mFixture.mWorld;
        TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        auto& scripts = *MWWorld::scriptHost(world);
        const auto killer = killedByPlayer ? ESM::FormKey::dynamic("player", 1) : ESM::FormKey{};
        ASSERT_TRUE(MWWorld::Game::killActor(world, f.mActor, killer));
        scripts.dispatchDeathEvents();
        scripts.dispatchDeathEvents();
        EXPECT_EQ(scripts.playerMiscStat(5), 0u);
        ASSERT_EQ(scripts.playerMiscStat(6), killedByPlayer ? 1u : 0u);
        const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        EXPECT_TRUE(saved.mPendingDeathEvents.empty());
        if (killedByPlayer)
            EXPECT_EQ(saved.mPlayer.mActorValues.at("pc_misc_stat.6"), 1);
    }
}

TEST(OblivionDialogueMenu, PlayerMiscStatsShareUnsignedScriptConditionAndSavedState)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& scripts = *MWWorld::scriptHost(world);
        const auto read = [&](int index) {
            return ObScript::asInteger(scripts.call("GetPCMiscStat", {}, {std::int64_t(index)}, {}, {}));
        };
        const auto modify = [&](int index, std::int64_t delta) {
            scripts.call("ModPCMiscStat", {}, {std::int64_t(index), delta}, {}, {});
        };
        const auto initial = MWWorld::Game::captureRuntimeState(world).serializeBinary();
        EXPECT_EQ(read(13), 0);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), initial);
        for (const int index : {0, 13, 33})
        {
            modify(index, -1);
            EXPECT_EQ(read(index), 4294967295LL);
            modify(index, 1);
            EXPECT_EQ(read(index), 0);
        }
        modify(13, 3);
        ESM4::PackageCondition condition{};
        condition.mFunction = 312;
        condition.mParameter1.mNumber = 13;
        condition.mOperator = ESM4::ConditionOperator::GreaterOrEqual;
        condition.mComparisonValue = 3;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
        const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, saved));
        auto invalid = saved;
        invalid.mPlayer.mActorValues["pc_misc_stat.13"] = .5;
        EXPECT_THROW(MWWorld::Game::prepareSaveState(world, invalid), std::invalid_argument);
        EXPECT_EQ(read(13), 3);
        EXPECT_THROW(read(-1), std::invalid_argument);
        EXPECT_THROW(read(34), std::invalid_argument);
        EXPECT_THROW(modify(13, 2147483648LL), ObScript::RuntimeError);
        modify(13, 1);
        EXPECT_EQ(read(13), 4);
        ESM::ESMWriter writer;
        auto stream = std::make_unique<std::stringstream>();
        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
        writer.save(*stream);
        writer.startRecord(ESM::REC_T4ST); saved.save(writer); writer.endRecord(ESM::REC_T4ST);
        ESM::ESMReader reader;
        reader.open(std::move(stream), "misc-stat-fixture");
        ASSERT_EQ(reader.getRecName(), ESM::REC_T4ST); reader.getRecHeader();
        MWWorld::Game::readState(world, reader);
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        EXPECT_EQ(read(13), 3);
    }
}

TEST(OblivionDialogueMenu, MurdererFlagIsPlayerOwnedIndependentOfCounterAndRestoresFromSave)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& scripts = *MWWorld::scriptHost(world);
        auto& ai = *MWMechanics::packageService(world);
        ESM4::PackageCondition condition{};
        condition.mFunction = 176;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mComparisonValue = 1;
        const auto query = [&] {
            for (const auto& self : {ESM::FormKey{}, key(0xa00), ESM::FormKey::dynamic("player", 1)})
            {
                ObScript::RuntimeContext context; context.mSelf = self;
                EXPECT_EQ(ObScript::asInteger(scripts.call("IsPCAMurderer", {}, {}, context, {})),
                    scripts.playerIsMurderer() ? 1 : 0);
            }
            for (const bool target : {false, true})
            {
                condition.mRunOnTarget = target;
                const auto expected = scripts.playerIsMurderer() ? ESM4::ConditionResult::True
                                                               : ESM4::ConditionResult::False;
                EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, {}, std::span(&condition, 1)), expected);
                EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, std::span(&condition, 1), {}), expected);
            }
        };
        const auto initial = MWWorld::Game::captureRuntimeState(world).serializeBinary();
        EXPECT_FALSE(scripts.playerIsMurderer());
        query();
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), initial);
        scripts.call("ModPCMiscStat", {}, {std::int64_t(32), std::int64_t(-1)}, {}, {});
        EXPECT_FALSE(scripts.playerIsMurderer()); // Modifying the counter does not notify a murder.
        scripts.notifyPlayerMurder();
        EXPECT_TRUE(scripts.playerIsMurderer());
        EXPECT_EQ(scripts.playerMiscStat(32), 0u); // Counter wrap leaves the murder flag set.
        query();
        const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, saved));
        for (const double invalid : {-1.0, .5, 2.0, std::numeric_limits<double>::infinity(),
                 std::numeric_limits<double>::quiet_NaN()})
        {
            auto bad = saved;
            bad.mPlayer.mActorValues["crime.murderer"] = invalid;
            if (std::isfinite(invalid))
                EXPECT_THROW(MWWorld::Game::prepareSaveState(world, bad), std::invalid_argument);
            else
                EXPECT_THROW(MWWorld::Game::prepareSaveState(world, bad), std::runtime_error);
            EXPECT_TRUE(scripts.playerIsMurderer());
        }
        const auto load = [&](const ESM4::RuntimeState& state) {
            ESM::ESMWriter writer;
            auto stream = std::make_unique<std::stringstream>();
            writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion); writer.save(*stream);
            writer.startRecord(ESM::REC_T4ST); state.save(writer); writer.endRecord(ESM::REC_T4ST);
            ESM::ESMReader reader; reader.open(std::move(stream), "murderer-state-fixture");
            ASSERT_EQ(reader.getRecName(), ESM::REC_T4ST); reader.getRecHeader();
            MWWorld::Game::readState(world, reader);
            ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        };
        auto legacy = saved;
        legacy.mPlayer.mActorValues.erase("crime.murderer");
        load(legacy);
        EXPECT_FALSE(scripts.playerIsMurderer());
        query();
        load(saved);
        EXPECT_TRUE(scripts.playerIsMurderer());
        EXPECT_EQ(scripts.playerMiscStat(32), 0u);
        query();
        auto clean = saved;
        clean.mPlayer.mActorValues["crime.murderer"] = 0;
        load(clean);
        EXPECT_FALSE(scripts.playerIsMurderer());
        query();
    }
}

TEST(OblivionDialogueMenu, InfamyConditionSharesReadOnlyPlayerAuthorityWithScriptQuery)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    auto& ai = *MWMechanics::packageService(world);
    ESM4::PackageCondition condition{};
    condition.mFunction = 251;
    condition.mOperator = ESM4::ConditionOperator::GreaterOrEqual;
    condition.mComparisonValue = 50;
    for (const int infamy : {0, 75, 25})
    {
        if (infamy) ASSERT_TRUE(MWWorld::Game::modifyPlayerInfamy(world, infamy - scripts.playerInfamy()));
        EXPECT_EQ(scripts.playerInfamy(), infamy);
        ObScript::RuntimeContext context; context.mSelf = key(0xa00);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetPCInfamy", {}, {}, context, {})), infamy);
        const auto before = MWWorld::Game::captureRuntimeState(world).serializeBinary();
        for (const bool target : {false, true})
        {
            condition.mRunOnTarget = target;
            const auto expected = infamy >= 50 ? ESM4::ConditionResult::True : ESM4::ConditionResult::False;
            EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, {}, std::span(&condition, 1)), expected);
            EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, std::span(&condition, 1), {}), expected);
        }
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), before);
    }
}

TEST(OblivionDialogueMenu, DispositionConditionUsesOppositeActorAndHonorsExplicitOverride)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    const auto actor = f.mActor.getCellRef().getFormKey();
    const auto player = ESM::FormKey::dynamic("player", 1);
    ASSERT_TRUE(MWWorld::Game::modifyPlayerInfamy(world, 0));
    ASSERT_TRUE(MWWorld::Game::modifyDisposition(world, actor, player, 20));
    const auto forward = MWWorld::Game::getScriptDisposition(world, actor, player);
    ASSERT_TRUE(forward);
    ASSERT_GT(*forward, 0);
    ESM4::PackageCondition condition{};
    condition.mFunction = 76;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = *forward;
    condition.mParameter1.mIsFormId = true;
    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
        ESM4::ConditionResult::True);
    condition.mParameter1.mReferenceKey = player;
    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
        ESM4::ConditionResult::True);
    const auto reverse = MWWorld::Game::getScriptDisposition(world, player, actor);
    ASSERT_TRUE(reverse);
    condition.mRunOnTarget = true;
    condition.mParameter1.mReferenceKey = {};
    condition.mComparisonValue = *reverse;
    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
        ESM4::ConditionResult::True);
    condition.mRunOnTarget = false;
    condition.mParameter1.mReferenceKey = key(0xdead);
    condition.mComparisonValue = 0;
    EXPECT_EQ(ai.evaluateDialogueConditions(f.mActor, world.getPlayerPtr(), std::span(&condition, 1)),
        ESM4::ConditionResult::True);

    // Exercise the low-process adapter with the same owned inputs/cache.
    ESM4::AIPackage package{};
    package.mId = {0xe54, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile};
    package.mFormKey = key(0xe54);
    package.mPackageType = ESM4::AIPackageType::Wander;
    condition.mParameter1.mReferenceKey = {};
    condition.mComparisonValue = *forward;
    package.mCanonicalConditions = {condition};
    world.getStore().getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
    auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
    npc.mAIPackageKeys = {package.mFormKey};
    world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    auto saved = MWWorld::Game::captureRuntimeState(world);
    ESM4::RuntimeActorAiState cold{};
    cold.mActor = actor; cold.mBase = key(0x800);
    cold.mCell = cold.mLastValidCell = ESM::FormKeyResolver(world.getContentFiles()).toFormKey(
        *f.mActor.getCell()->getCell()->getId().getIf<ESM::FormId>());
    cold.mTarget = player;
    cold.mTier = ESM4::ProcessTier::Low;
    saved.mActorAi = {cold};
    const auto actorId = ESM::FormKeyResolver(world.getContentFiles()).toFormId(actor);
    ASSERT_TRUE(actorId);
    ASSERT_EQ(world.getWorldModel().getPtr(*actorId), f.mActor);
    world.getWorldModel().deregisterLiveCellRef(*f.mActor.getBase());
    EXPECT_TRUE(world.getWorldModel().getPtr(*actorId).isEmpty());
    ASSERT_NO_THROW(ai.restore(saved));
    ai.updateUnloaded(.5f);
    const auto* selected = ai.state(actor);
    ASSERT_TRUE(selected);
    EXPECT_EQ(selected->mConditionResult, ESM4::ConditionResult::True);
    EXPECT_TRUE(world.getWorldModel().getPtr(*actorId).isEmpty());
    world.getWorldModel().registerPtr(f.mActor);
}

TEST(OblivionDialogueMenu, EmptyOwnedCrimeLedgerRejectsCrimeGreeting)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    ASSERT_TRUE(MWMechanics::combatService(world)->crimeContracts().mIncidents.empty());
    ESM4::PackageCondition condition{};
    condition.mFunction = 122;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mParameter1.mIsFormId = true;
    condition.mParameter1.mReferenceKey = ESM::FormKey::dynamic("player", 1);
    for (const int offense : {-1, 0, 1, 2, 3, 4, 5, 6})
    {
        condition.mParameter2.mNumber = offense;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
    }
}

TEST(OblivionDialogueMenu, OwnedCellConditionUsesNpcIdentityAndRequiredFactionRank)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        const auto npc = *store.search<ESM4::Npc>(key(0x800));
        ESM4::Cell cell{};
        cell.mId = ESM::RefId(ESM::FormId{0x812, npc.mId.mContentFile});
        cell.mFormKey = key(0x812);
        cell.mEditorId = "OwnedCellConditionRoom";
        cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        auto& resident = world.getWorldModel().getCell(cell.mId);
        f.mActor = f.mActor.getCell()->moveTo(f.mActor, &resident);
        world.getWorldModel().registerPtr(f.mActor);
        ESM4::PackageCondition condition{};
        condition.mFunction = 146;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        const auto check = [&](bool expected) {
            condition.mComparisonValue = expected ? 1 : 0;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
                f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
        };
        check(false); // Being allowed in an unowned cell does not make it yours.
        cell.mOwner = npc.mId;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        check(true);
        auto otherNpc = npc;
        otherNpc.mId = {0x813, npc.mId.mContentFile};
        otherNpc.mFormKey = key(0x813);
        otherNpc.mEditorId = "OtherCellOwner";
        store.getWritable<ESM4::Npc>().insertStatic(otherNpc, key(0x813));
        cell.mOwner = otherNpc.mId;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        check(false);
        ESM4::Faction faction{};
        faction.mId = {0x814, npc.mId.mContentFile};
        faction.mFormKey = key(0x814);
        faction.mFactionFlags = 0;
        store.getWritable<ESM4::Faction>().insertStatic(faction, key(0x814));
        cell.mOwner = faction.mId;
        for (const int required : {-1, 0, 2})
        {
            cell.mOwnershipRank = required;
            store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
            for (const int rank : {-1, 0, 1, 2, 3})
            {
                auto actorBase = npc;
                actorBase.mFactions = {{faction.mId.toUint32(), static_cast<std::int8_t>(rank), 0, 0, 0}};
                store.getWritable<ESM4::Npc>().insertStatic(actorBase, key(0x800));
                check(rank >= (required == -1 ? 0 : required));
            }
        }
    }
}

TEST(OblivionDialogueMenu, TrespassingUsesCellPolicyAndNativeSubjectMembership)
{
    MenuFixture f;
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto npc = *store.search<ESM4::Npc>(key(0x800));
    ESM4::Cell cell{};
    cell.mId = ESM::RefId(ESM::FormId{0x815, npc.mId.mContentFile});
    cell.mFormKey = key(0x815);
    cell.mEditorId = "TrespassConditionRoom";
    cell.mCellFlags = ESM4::CELL_Interior;
    store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
    auto& resident = world.getWorldModel().getCell(cell.mId);
    f.mActor = f.mActor.getCell()->moveTo(f.mActor, &resident);
    world.getWorldModel().registerPtr(f.mActor);
    world.getPlayer().setCell(&resident);
    ESM4::PackageCondition condition{};
    condition.mFunction = 145;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    const auto check = [&](bool expected) {
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        condition.mComparisonValue = expected ? 1 : 0;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
    };
    check(false);
    cell.mOwner = npc.mId;
    check(false);
    auto other = npc;
    other.mId = {0x816, npc.mId.mContentFile};
    other.mFormKey = key(0x816);
    other.mEditorId = "TrespassRoomOwner";
    store.getWritable<ESM4::Npc>().insertStatic(other, other.mFormKey);
    cell.mOwner = other.mId;
    check(true);
    for (const auto flag : {ESM4::CELL_Public, ESM4::CELL_HandChgd})
    {
        cell.mCellFlags = ESM4::CELL_Interior | flag;
        check(false);
    }
    cell.mCellFlags = ESM4::CELL_Interior;
    ESM4::GlobalVariable global{};
    global.mId = {0x818, npc.mId.mContentFile};
    global.mType = 'f';
    global.mValue = 0; // Identity grants permission; its numeric value is irrelevant.
    store.getWritable<ESM4::GlobalVariable>().insertStatic(global, key(0x818));
    cell.mGlobal = global.mId;
    check(false);
    cell.mGlobal = {};
    ESM4::Class cls{};
    cls.mId = {0x817, npc.mId.mContentFile};
    cls.mData.mFlags = 2;
    store.getWritable<ESM4::Class>().insertStatic(cls, key(0x817));
    npc.mClass = cls.mId;
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    check(false);
    cls.mData.mFlags = 0;
    store.getWritable<ESM4::Class>().insertStatic(cls, key(0x817));
    check(true);
    ESM4::Faction faction{};
    faction.mId = {0x819, npc.mId.mContentFile};
    faction.mFormKey = key(0x819);
    faction.mFactionFlags = 8;
    store.getWritable<ESM4::Faction>().insertStatic(faction, faction.mFormKey);
    cell.mOwner = faction.mId;
    cell.mOwnershipRank = 2;
    npc.mFactions = {{faction.mId.toUint32(), 2, 0, 0, 0}};
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    check(false); // Raw flag8 does not filter NPC membership.
    condition.mRunOnTarget = true;
    check(true); // The actual Player query filters this faction to rank-1.
}

TEST(OblivionDialogueMenu, ClassDefaultQueryTracksUsesAndRetainsRealClassIdentityAcrossDisabledTracking)
{
    for (const bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        const auto file = store.search<ESM4::Npc>(key(0x800))->mId.mContentFile;
        for (const auto [id, specialization] : {std::pair{0x820u, 0u}, std::pair{0x821u, 2u},
                 std::pair{0x822u, 0u}, std::pair{0x823u, 0u}})
        {
            ESM4::Class cls{};
            cls.mId = {id, file};
            cls.mData.mFavoredAttributes = {0, 1};
            cls.mData.mSpecialization = specialization;
            for (std::size_t i = 0; i < 7; ++i) cls.mData.mMajorSkills[i] = 12 + i;
            store.getWritable<ESM4::Class>().insertStatic(cls, key(id));
            ESM::Class shared;
            shared.blank();
            shared.mId = ESM::RefId(cls.mId);
            shared.mData.mSpecialization = specialization;
            store.getWritable<ESM::Class>().insertStatic(shared);
        }
        unsigned settingId = 0x840;
        for (const auto [name, id] : {std::pair{"iClassCharactergenClass", 0x820u},
                 std::pair{"iClassAcrobat", 0x821u}, std::pair{"iClassWarrior", 0x822u}})
        {
            ESM4::GameSetting setting{};
            setting.mId = {settingId, file};
            setting.mEditorId = name;
            setting.mData = static_cast<std::int32_t>(id);
            store.getWritable<ESM4::GameSetting>().insertStatic(setting, key(settingId++));
        }
        for (unsigned i = 0; i < 21; ++i)
        {
            ESM4::Skill skill{};
            skill.mId = {0x850 + i, file};
            skill.mFormKey = key(0x850 + i);
            skill.mIndex = 12 + i;
            skill.mData = ESM4::SkillData{12 + i, 0, i / 7, {1.f, 2.f}};
            store.getWritable<ESM4::Skill>().insertStatic(skill, skill.mFormKey);
        }
        auto race = *store.search<ESM4::Race>(key(0x810));
        race.mTES4SkillBonuses.emplace();
        for (auto& bonus : *race.mTES4SkillBonuses) bonus = {-1, 0};
        store.getWritable<ESM4::Race>().insertStatic(race, key(0x810));
        ESM::Race sharedRace;
        sharedRace.blank();
        sharedRace.mId = ESM::RefId(race.mId);
        store.getWritable<ESM::Race>().insertStatic(sharedRace);
        ESM4::Npc playerSource{};
        playerSource.mId = {7, file + 1};
        playerSource.mFormKey = ESM::FormKey::content("Oblivion.esm", 7);
        playerSource.mIsTES4 = true;
        playerSource.mData.attribs = {40, 40, 40, 40, 40, 40, 40, 40};
        playerSource.mData.skills.handToHand = 5;
        playerSource.mData.health = 80;
        playerSource.mBaseConfig.tes4.fatigue = 160;
        store.getWritable<ESM4::Npc>().insertStatic(playerSource, playerSource.mFormKey);
        const auto selectClass = [&](unsigned id) {
            auto base = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
            base.mClass = ESM::RefId(ESM::FormId{id, file});
            base.mRace = ESM::RefId(race.mId);
            auto prepared = store.preparePlayerRecord(base);
            world.getPlayer().set(prepared.commit());
        };
        selectClass(0x820);
        ASSERT_TRUE(MWWorld::Game::initializePlayerActor(world));
        auto* scripts = MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const std::vector<ObScript::Value> enabled{std::int64_t(1)};
        scripts->call("SetInCharGen", {}, enabled, context, {});
        EXPECT_TRUE(MWWorld::oblivionIsClassDefault(world, key(0x821)));
        EXPECT_EQ(MWWorld::oblivionClassDefaultMatch(world), 0u);
        ASSERT_TRUE(Oblivion::playerState(world.getPlayer()).getCharacterGenerationState());
        EXPECT_EQ(Oblivion::playerState(world.getPlayer()).getCharacterGenerationState()->mRecommendedClass, key(0x821));
        MWWorld::recordOblivionCharacterGenerationSkillUse(world.getPlayerPtr(), ESM::Skill::HandToHand, 0, 3.f);
        EXPECT_EQ((*Oblivion::playerState(world.getPlayer()).getCharacterGenerationState()->mSkillUses)[5], 3);
        EXPECT_TRUE(MWWorld::oblivionIsClassDefault(world, key(0x822)));
        EXPECT_EQ(MWWorld::oblivionClassDefaultMatch(world), 1u);
        EXPECT_EQ(Oblivion::playerState(world.getPlayer()).getCharacterGenerationState()->mRecommendedClass, key(0x822));
        selectClass(0x822);
        EXPECT_EQ(ObScript::asInteger(scripts->call("GetClassDefaultMatch", {}, {}, context, {})), 2);
        selectClass(0x823);
        // The current class differs but shares specialization with the recommendation.
        // Identity condition228 must use the recommendation and ignore its actor subject.
        EXPECT_TRUE(MWWorld::oblivionIsClassDefault(world, key(0x822)));
        EXPECT_FALSE(MWWorld::oblivionIsClassDefault(world, key(0x823)));
        EXPECT_FALSE(MWWorld::oblivionIsClassDefault(world, key(0x800)));
        const std::vector<ObScript::Value> classArgument{ObScript::ReferenceValue{key(0x822), {}}};
        EXPECT_EQ(ObScript::asInteger(scripts->call("GetIsClassDefault", {}, classArgument, context, {})), 1);
        ESM4::PackageCondition identity{};
        identity.mFunction = 228;
        identity.mParameter1.mReferenceKey = key(0x822);
        identity.mOperator = ESM4::ConditionOperator::Equal;
        identity.mComparisonValue = 1;
        for (const bool target : {false, true})
        {
            identity.mRunOnTarget = target;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
                f.mActor, world.getPlayerPtr(), std::span(&identity, 1)), ESM4::ConditionResult::True);
        }
        identity.mParameter1.mReferenceKey = key(0x823);
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&identity, 1)), ESM4::ConditionResult::False);
        ESM4::PackageCondition condition{};
        condition.mFunction = 229;
        condition.mOperator = ESM4::ConditionOperator::Equal;
        condition.mComparisonValue = 1;
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
            f.mActor, world.getPlayerPtr(), std::span(&condition, 1)), ESM4::ConditionResult::True);
        const std::vector<ObScript::Value> disabled{std::int64_t(0)};
        scripts->call("SetInCharGen", {}, disabled, context, {});
        const auto saved = Oblivion::playerState(world.getPlayer()).getCharacterGenerationState();
        EXPECT_FALSE(saved->mSkillUses);
        EXPECT_EQ(saved->mRecommendedClass, key(0x822));
        EXPECT_EQ(MWWorld::oblivionClassDefaultMatch(world), 1u);
        MWWorld::recordOblivionCharacterGenerationSkillUse(world.getPlayerPtr(), ESM::Skill::HandToHand, 0, 10.f);
        EXPECT_EQ(Oblivion::playerState(world.getPlayer()).getCharacterGenerationState(), saved);

    }
}

TEST(OblivionDialogueMenu, GeneralConversationUsesItsLocalizedNameSpeakerFlagsAndResponseHistory)
{
    MenuFixture f(0, true, {}, true);
    f.mFixture.mEnvironment.setDialogueManager(f.mMenu);
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto greeting = *store.search<ESM4::DialogInfo>(key(0x902));
    greeting.mChoiceTopics.clear();
    store.getWritable<ESM4::DialogInfo>().insertStatic(greeting, key(0x902));
    Callback callback;
    ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
    ASSERT_EQ(f.stage(), 20);
    ASSERT_FALSE(f.mMenu.isInChoice());
    auto& scripts = *MWWorld::scriptHost(world);
    EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{"News"}));
    EXPECT_FALSE(scripts.hasSpokenDialogueInfo(key(0x908)));
    const auto actor = f.mActor.getCellRef().getFormKey();
    auto npc = *store.search<ESM4::Npc>(key(0x800));
    npc.mBaseConfig.tes4.flags |= ESM4::Npc::TES4_NoRumors;
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    ASSERT_TRUE(scripts.hasNoRumors(actor));
    EXPECT_TRUE(f.mMenu.getAvailableTopics().empty());
    callback.mResponses.clear();
    f.mMenu.keywordSelected("News", &callback);
    EXPECT_TRUE(callback.mResponses.empty());
    EXPECT_EQ(f.stage(), 20);
    npc.mBaseConfig.tes4.flags &= ~ESM4::Npc::TES4_NoRumors;
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{"News"}));
    f.mMenu.keywordSelected("NEWS", &callback);
    EXPECT_EQ(callback.mResponses, (std::vector<std::string>{"First response"}));
    EXPECT_TRUE(scripts.hasSpokenDialogueInfo(key(0x908)));
    EXPECT_EQ(f.stage(), 30);
    scripts.setStage(key(0x900), 20);
    EXPECT_TRUE(f.mMenu.getAvailableTopics().empty());
}

TEST(OblivionDialogueMenu, HeardTopicsBelongToTheSpeakerAndSurviveRestoringTheReference)
{
    for (const auto flags : { 0, int(ESM4::INFO_Random | ESM4::INFO_RandomEnd) })
    {
        SCOPED_TRACE(flags);
        MenuFixture f(0, true, {}, true);
        f.mFixture.mEnvironment.setDialogueManager(f.mMenu);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        auto greeting = *store.search<ESM4::DialogInfo>(key(0x902));
        greeting.mChoiceTopics.clear();
        store.getWritable<ESM4::DialogInfo>().insertStatic(greeting, key(0x902));
        auto reply = *store.search<ESM4::DialogInfo>(key(0x908));
        reply.mInfoFlags = flags;
        // Allow the same reply after its result script advances the quest.
        reply.mCanonicalConditions.clear();
        store.getWritable<ESM4::DialogInfo>().insertStatic(reply, key(0x908));
        Callback callback;
        const auto topic = ESM::RefId::stringRefId("News");
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{ "News" }));
        EXPECT_EQ(f.mMenu.getTopicFlag(topic), 0);
        const auto before = MWWorld::Game::captureRuntimeState(world);
        f.mMenu.keywordSelected("News", &callback);
        ASSERT_EQ(f.stage(), 30);
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{ "News" }));
        EXPECT_EQ(f.mMenu.getTopicFlag(topic), MWBase::DialogueManager::Exhausted);
        const auto after = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        const auto history = std::string("native.dialogue.heard.") + key(flags ? 0x907 : 0x908).serialize();
        const auto check = [&](const ESM4::RuntimeState& state, bool heard) {
            int count = 0;
            for (const auto& ref : state.mReferences)
                if (ref.mCustomState.contains(history))
                {
                    EXPECT_EQ(ref.mKey, key(0xa00));
                    ++count;
                }
            EXPECT_EQ(count, int(heard));
        };
        check(before, false);
        check(after, true);
        f.mMenu.goodbyeSelected();
        TestingOpenMW::readNativeSnapshot(f.mFixture, after);
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        check(MWWorld::Game::captureRuntimeState(world), true);
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{ "News" }));
        EXPECT_EQ(f.mMenu.getTopicFlag(topic), MWBase::DialogueManager::Exhausted);
        f.mMenu.goodbyeSelected();
        TestingOpenMW::readNativeSnapshot(f.mFixture, before);
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        check(MWWorld::Game::captureRuntimeState(world), false);
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{ "News" }));
        EXPECT_EQ(f.mMenu.getTopicFlag(topic), 0);
    }
}

TEST(OblivionDialogueMenu, LearnedNativeTopicsUseConditionsAndPersistAcrossContentRemapping)
{
    std::string savedTopics;
    for (bool shifted : {false, true})
    {
        MenuFixture f(0, shifted);
        f.mFixture.mEnvironment.setDialogueManager(f.mMenu);
        auto& store = f.mFixture.mWorld.getStore();
        auto greeting = *store.search<ESM4::DialogInfo>(key(0x902));
        greeting.mChoiceTopics.clear();
        store.getWritable<ESM4::DialogInfo>().insertStatic(greeting, key(0x902));
        Callback callback;
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_FALSE(f.mMenu.isInChoice());
        EXPECT_FALSE(f.mMenu.isGoodbye());
        EXPECT_TRUE(f.mMenu.getChoices().empty());
        EXPECT_TRUE(f.mMenu.getAvailableTopics().empty());
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        if (!shifted)
        {
            for (auto id : {0x903u, 0x905u, 0x903u})
                scripts.call("AddTopic", {}, {ObScript::ReferenceValue{key(id), {}}}, context, {});
            EXPECT_THROW(scripts.call("AddTopic", {}, {ObScript::ReferenceValue{key(0x800), {}}}, context, {}),
                ObScript::RuntimeError);
            ESM::ESMWriter writer;
            std::stringstream stream;
            writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
            writer.save(stream);
            Loading::Listener listener;
            f.mMenu.write(writer, listener);
            writer.close();
            savedTopics = stream.str();
        }
        auto stream = std::make_unique<std::stringstream>(savedTopics);
        ESM::ESMReader reader;
        reader.open(std::move(stream), "native-learned-topics");
        const auto file = store.search<ESM4::Dialogue>(key(0x903))->mId.mContentFile;
        std::map<int, int> mapping{{0, file}};
        reader.setContentFileMapping(&mapping);
        ASSERT_EQ(reader.getRecName(), ESM::REC_DIAS);
        reader.getRecHeader();
        f.mMenu.readRecord(reader, ESM::REC_DIAS);
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{"Continue through the passage"}));

        // Prepared restoration must retain native IDs too, and duplicates must
        // remain one learned topic after actual serialization/remapping.
        ESM::DialogueState state;
        state.mKnownTopics = {ESM::RefId(ESM::FormId{0x903, file}), ESM::RefId(ESM::FormId{0x905, file})};
        auto restore = f.mMenu.prepareDialogueState(std::move(state), store);
        f.mMenu.clear();
        ASSERT_TRUE(restore());
        ASSERT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(f.mMenu.getAvailableTopics(), (std::list<std::string>{"Continue through the passage"}));
        const auto responses = callback.mResponses.size();
        f.mMenu.keywordSelected("This question must stay hidden", &callback);
        EXPECT_EQ(callback.mResponses.size(), responses); // Learned, but its stage99 condition fails.
        f.mMenu.keywordSelected("CONTINUE THROUGH THE PASSAGE", &callback);
        EXPECT_EQ(f.stage(), 30);
        EXPECT_EQ(callback.mResponses.size(), responses + 1);
        EXPECT_TRUE(f.mMenu.isGoodbye());
        EXPECT_TRUE(f.mMenu.getAvailableTopics().empty());
    }
}

TEST(OblivionDialogueMenu, ScriptedPlayerConversationUsesGreetingResultsAndActorHistory)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::function<void(const MWWorld::Ptr&)> mOpen;
        unsigned mCalls = 0;
        bool containsMode(MWGui::GuiMode mode) const override { return mode == MWGui::GM_Dialogue && mCalls > 0; }
        void pushGuiMode(MWGui::GuiMode mode, const MWWorld::Ptr& actor) override
        {
            EXPECT_EQ(mode, MWGui::GM_Dialogue);
            ++mCalls;
            mOpen(actor);
        }
    };
    for (const bool shifted : {false, true})
    {
        Windows windows;
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        f.mFixture.mEnvironment.setWindowManager(windows);
        f.mFixture.mEnvironment.setDialogueManager(f.mMenu);
        Callback callback;
        windows.mOpen = [&](const MWWorld::Ptr& actor) {
            EXPECT_EQ(actor, f.mActor);
            EXPECT_TRUE(f.mMenu.startDialogue(actor, &callback));
        };
        auto& scripts = *MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const ObScript::Value player = ObScript::ReferenceValue{ESM::FormKey::dynamic("player", 1), {}};
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetTalkedToPC", {}, {}, context, {})), 0);
        EXPECT_EQ(ObScript::asInteger(scripts.call("StartConversation", {}, {player}, context, {})), 1);
        // Repeating the seated quest trigger must leave the first greeting and choices intact.
        EXPECT_EQ(ObScript::asInteger(scripts.call("StartConversation", {}, {player}, context, {})), 0);
        EXPECT_EQ(windows.mCalls, 1u);
        EXPECT_EQ(callback.mResponses, (std::vector<std::string>{"First response", "Second response"}));
        EXPECT_EQ(f.stage(), 20);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetTalkedToPC", {}, {}, context, {})), 1);
        EXPECT_FALSE(world.getPlayerPtr().getClass().getCreatureStats(world.getPlayerPtr()).hasTalkedToPlayer());
        context.mEvent = "gamemode";
        EXPECT_EQ(ObScript::asInteger(scripts.call("StartConversation", {},
            {player, ObScript::ReferenceValue{key(0x903), {}}}, context, {})), 0);
        EXPECT_EQ(windows.mCalls, 1u);
        EXPECT_EQ(f.stage(), 20);
        // A result script can hand off to another explicit topic.
        context.mEvent = "__result";
        EXPECT_EQ(ObScript::asInteger(scripts.call("StartConversation", {},
            {player, ObScript::ReferenceValue{key(0x903), {}}}, context, {})), 1);
        EXPECT_EQ(windows.mCalls, 2u);
        EXPECT_EQ(f.stage(), 30);
        f.mActor.getRefData().disable();
        EXPECT_EQ(ObScript::asInteger(scripts.call("StartConversation", {}, {player}, context, {})), 0);
        EXPECT_EQ(windows.mCalls, 2u);
    }
}

TEST(OblivionDialogueMenu, ScriptedPlayerTopicBypassesGreetingAndUsesOriginalResults)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::function<void(const MWWorld::Ptr&)> mOpen;
        unsigned mCalls = 0;
        void pushGuiMode(MWGui::GuiMode mode, const MWWorld::Ptr& actor) override
        {
            EXPECT_EQ(mode, MWGui::GM_Dialogue);
            ++mCalls;
            mOpen(actor);
        }
    };
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        Windows windows;
        MenuFixture f(ESM4::INFO_Goodbye, shifted);
        f.mFixture.mEnvironment.setWindowManager(windows);
        f.mFixture.mEnvironment.setDialogueManager(f.mMenu);
        Callback callback;
        windows.mOpen = [&](const auto& actor) { EXPECT_TRUE(f.mMenu.startDialogue(actor, &callback)); };
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const ObScript::Value player = ObScript::ReferenceValue{ESM::FormKey::dynamic("player", 1), {}};
        const auto start = [&](const ESM::FormKey& topic) {
            return ObScript::asInteger(scripts.call("StartConversation", {},
                {player, ObScript::ReferenceValue{topic, {}}}, context, {}));
        };
        // No eligible response must neither open the UI nor leave a pending root.
        EXPECT_EQ(start(key(0x905)), 0);
        EXPECT_EQ(start(key(0xdead)), 0);
        EXPECT_EQ(windows.mCalls, 0u);
        EXPECT_TRUE(callback.mResponses.empty());
        EXPECT_EQ(f.stage(), 0);
        // The explicit response requires stage20; it ends at30. GREETING has
        // two different responses and would set stage20 again.
        scripts.call("SetStage", {}, {ObScript::ReferenceValue{key(0x900), {}}, std::int64_t(20)}, context, {});
        EXPECT_EQ(start(key(0x903)), 1);
        EXPECT_EQ(windows.mCalls, 1u);
        EXPECT_EQ(callback.mResponses, (std::vector<std::string>{"First response"}));
        EXPECT_TRUE(f.mMenu.isGoodbye());
        EXPECT_EQ(f.stage(), 30);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetTalkedToPC", {}, {}, context, {})), 1);
        ESM4::RuntimeState state;
        scripts.capture(state);
        EXPECT_NE(std::find(state.mSpokenDialogueInfos.begin(), state.mSpokenDialogueInfos.end(), key(0x904)),
            state.mSpokenDialogueInfos.end());
        EXPECT_EQ(std::find(state.mSpokenDialogueInfos.begin(), state.mSpokenDialogueInfos.end(), key(0x902)),
            state.mSpokenDialogueInfos.end());
        // The override is consumed: an ordinary subsequent opening uses GREETING.
        callback.mResponses.clear();
        EXPECT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(callback.mResponses, (std::vector<std::string>{"First response", "Second response"}));
        EXPECT_EQ(f.stage(), 30); // A lower stage result does not undo original quest progress.
        windows.mOpen = [](const auto&) { throw std::runtime_error("UI opening failed"); };
        EXPECT_THROW(start(key(0x901)), std::runtime_error);
        callback.mResponses.clear();
        EXPECT_TRUE(f.mMenu.startDialogue(f.mActor, &callback));
        EXPECT_EQ(callback.mResponses.size(), 2u);
    }
}

TEST(OblivionDialogueMenu, NativeMessageBoxRetainsButtonsAfterFormatArgumentsAndReadsUiSelection)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::string mText;
        std::vector<std::string> mButtons;
        bool mBlock = true;
        bool mHasDone = true;
        int mChoice = -1;
        void interactiveMessageBox(std::string_view text, const std::vector<std::string>& buttons,
            bool block, int) override
        {
            mText = text;
            mButtons = buttons;
            mBlock = block;
        }
        std::string_view getGameSettingString(std::string_view name, std::string_view fallback) override
        {
            EXPECT_TRUE(fallback.empty());
            if (name == "sDone")
                return mHasDone ? "Acknowledge" : fallback;
            EXPECT_EQ(name, "sOK");
            EXPECT_FALSE(mHasDone);
            return "Accept";
        }
        int readPressedButton() override { return std::exchange(mChoice, -1); }
    };
    for (bool shifted : {false, true})
    {
        Windows windows;
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        f.mFixture.mEnvironment.setWindowManager(windows);
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const std::vector<ObScript::Value> exit{
            std::string("Before exiting the sewers, you may revise your character."),
            std::string("Edit Race"), std::string("Edit Birthsign"), std::string("Edit Class"),
            std::string("Finished - Exit Sewers")};
        scripts.call("MessageBox", {}, exit, context, {});
        EXPECT_EQ(windows.mText, std::get<std::string>(exit[0]));
        EXPECT_EQ(windows.mButtons, (std::vector<std::string>{"Edit Race", "Edit Birthsign", "Edit Class",
            "Finished - Exit Sewers"}));
        EXPECT_FALSE(windows.mBlock);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), -1);
        windows.mChoice = 3;
        auto unrelated = context;
        unrelated.mSelf = ESM::FormKey::dynamic("player", 1);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, unrelated, {})), -1);
        EXPECT_EQ(windows.mChoice, 3);
        auto retained = scripts.retainRuntime();
        ASSERT_TRUE(retained.detach());
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), -1);
        EXPECT_EQ(windows.mChoice, 3);
        ASSERT_TRUE(retained.restore());
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), 3);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), -1);

        // Quest/global calls without a reference use script identity, rather
        // than letting an unrelated quest's unconditional poll steal a result.
        auto global = context;
        global.mSelf = key(0x9000);
        global.mUnit.mOwner = key(0x9001);
        scripts.call("MessageBox", {}, exit, global, {});
        windows.mChoice = 2;
        auto otherGlobal = global;
        otherGlobal.mUnit.mOwner = key(0x9002);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, otherGlobal, {})), -1);
        EXPECT_EQ(windows.mChoice, 2);
        auto sameScript = global;
        sameScript.mSelf = key(0x9003);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, sameScript, {})), 2);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, global, {})), -1);

        const std::vector<ObScript::Value> formatted{std::string("%s: %.0f / %03d (100%%)"),
            std::string("Score"), 2.25, std::int64_t(7), std::string("Continue"), std::string("Cancel")};
        scripts.call("MessageBox", {}, formatted, context, {});
        EXPECT_EQ(windows.mText, "Score: 2 / 007 (100%)");
        EXPECT_EQ(windows.mButtons, (std::vector<std::string>{"Continue", "Cancel"}));
        std::string toast;
        windows.mMessageCallback = [&](std::string_view text, MWGui::ShowInDialogueMode) { toast = text; };
        scripts.call("MessageBox", {}, {std::string("Button = %.0f"), std::int64_t(3)}, context, {});
        EXPECT_EQ(windows.mText, "Button = 3");
        EXPECT_EQ(windows.mButtons, (std::vector<std::string>{"Acknowledge"}));
        EXPECT_TRUE(toast.empty());
        windows.mChoice = 0;
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), 0);
        windows.mHasDone = false;
        scripts.call("MessageBox", {}, {std::string("Nothing happens.")}, context, {});
        EXPECT_EQ(windows.mButtons, (std::vector<std::string>{"Accept"}));
        EXPECT_TRUE(toast.empty());
        windows.mChoice = 0;
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetButtonPressed", {}, {}, context, {})), 0);
        scripts.call("Message", {}, {std::string("Value %d"), std::int64_t(4)}, context, {});
        EXPECT_EQ(toast, "Value 4");
        // The crime greeting passes one format argument and a separate
        // trailing number. Neither command consumes a modal reply.
        windows.mChoice = 1;
        context.mUnit.mContext = ObScript::ExecutionContext::DialogueResult;
        scripts.call("Message", {}, {std::string("Current Bounty: %.0f"), 250., std::int64_t(10)}, context, {});
        EXPECT_EQ(toast, "Current Bounty: 250");
        scripts.call("Message", {}, {std::string("The lever is stuck and will not budge."), 5.}, context, {});
        EXPECT_EQ(toast, "The lever is stuck and will not budge.");
        EXPECT_EQ(windows.mChoice, 1);
        EXPECT_THROW(scripts.call("Message", {}, {std::string("Value %d"), 7., std::string("bad")}, context, {}),
            ObScript::RuntimeError);
        EXPECT_THROW(scripts.call("MessageBox", {}, {std::string("Value %g")}, context, {}), ObScript::RuntimeError);
        EXPECT_THROW(scripts.call("MessageBox", {}, {std::string("Text"), std::int64_t(4)}, context, {}),
            ObScript::RuntimeError);
    }
}

TEST(OblivionDialogueMenu, NativeWeekdayUsesElapsedDaysAndPcAchievementHasNoSideEffects)
{
    for (bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        auto& scripts = *MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        for (const auto [days, expected] : std::vector<std::pair<int, int>>{
                 {0, 0}, {1, 1}, {6, 6}, {7, 0}, {8, 1}, {12, 5}, {365, 1}, {10000, 4}})
        {
            world.setGlobalInt(MWWorld::Globals::sDaysPassed, days);
            EXPECT_EQ(ObScript::asInteger(scripts.call("GetDayOfWeek", {}, {}, context, {})), expected);
        }
        // A changed counter is read immediately, without a cached weekday.
        world.setGlobalInt(MWWorld::Globals::sDaysPassed, 7);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetDayOfWeek", {}, {}, context, {})), 0);
        // PC AddAchievement must not alter inventory, quests or character state.
        const auto inventory = MWWorld::Game::captureInventory(world, world.getPlayerPtr());
        const auto stage = f.stage();
        const auto sequence = f.sequence();
        EXPECT_NO_THROW(scripts.call("AddAchievement", {}, {std::int64_t(1)}, context, {}));
        EXPECT_EQ(MWWorld::Game::captureInventory(world, world.getPlayerPtr()), inventory);
        EXPECT_EQ(f.stage(), stage);
        EXPECT_EQ(f.sequence(), sequence);
        EXPECT_EQ(ObScript::asInteger(scripts.call("GetDayOfWeek", {}, {}, context, {})), 0);
    }
}

TEST(OblivionDialogueMenu, PausingABlockingInteractionDefersWorldReplacement)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        int mButton = -1;
        int mPrompts = 0;
        void interactiveMessageBox(std::string_view, const std::vector<std::string>&, bool, int) override
        {
            ++mPrompts;
        }
        int readPressedButton() override { return std::exchange(mButton, -1); }
    } windows;
    MenuFixture f;
    f.mFixture.mEnvironment.setWindowManager(windows);
    MWState::StateManager state(f.mFixture.mDirectory / "blocking-test", {"headless.esm"});
    f.mFixture.mEnvironment.setStateManager(state);
    state.resumeGame();
    EXPECT_FALSE(state.shouldEndBlockingMenu(-1));
    state.askLeaveGame({}, {}, {});
    EXPECT_EQ(windows.mPrompts, 1);
    EXPECT_FALSE(state.shouldEndBlockingMenu(-1));
    windows.mButton = 0;
    EXPECT_FALSE(state.shouldEndBlockingMenu(windows.mButton));
    EXPECT_EQ(windows.mButton, -1);
    state.askLeaveGame({}, {}, {});
    EXPECT_EQ(windows.mPrompts, 2);
    windows.mButton = 2;
    EXPECT_TRUE(state.shouldEndBlockingMenu(windows.mButton));
    EXPECT_EQ(windows.mButton, 2);
    EXPECT_FALSE(state.hasQuitRequest());
    state.update(0);
    EXPECT_TRUE(state.hasQuitRequest());
    EXPECT_FALSE(state.shouldEndBlockingMenu(-1));
    state.requestLoad(nullptr, "next.omwsave");
    EXPECT_TRUE(state.shouldEndBlockingMenu(-1));
}

TEST(OblivionDialogueMenu, ResistedAttackUsesWinningSettingThenInstalledWordsThenEffect)
{
    MenuFixture f;
    auto& store = f.mFixture.mWorld.getStore();
    const auto file = store.search<ESM4::Npc>(key(0x800))->mId.mContentFile;
    EXPECT_TRUE(Oblivion::resistedWeaponMessage(store).empty());
    ESM4::EffectSetting effect{};
    effect.mId = {0x1893, file};
    effect.mEffectCode = ESM::fourCC("RSNW");
    effect.mFullName = "Resist Normal Weapons";
    store.getWritable<ESM4::EffectSetting>().insertStatic(effect, key(0x1893));
    const auto hint = [&](unsigned id, std::string text) {
        ESM4::LoadScreen screen{};
        screen.mId = {id, file};
        screen.mDescription = std::move(text);
        store.getWritable<ESM4::LoadScreen>().insertStatic(screen, ESM::FormKey::content("Oblivion.esm", id));
    };
    hint(0xc853f, "Your");
    hint(0xc75ab, "attack");
    EXPECT_EQ(Oblivion::resistedWeaponMessage(store), effect.mFullName);
    ESM4::DialogInfo line{};
    line.mId = {0x83f49, file};
    line.mResponses.emplace_back().mText = "has no effect,";
    store.getWritable<ESM4::DialogInfo>().insertStatic(line, ESM::FormKey::content("Oblivion.esm", 0x83f49));
    EXPECT_EQ(Oblivion::resistedWeaponMessage(store), "Your attack has no effect.");
    ESM4::GameSetting message{};
    message.mId = {0xf61, file};
    message.mEditorId = "sNormalWeaponsResisted";
    message.mData = effect.mFullName;
    store.getWritable<ESM4::GameSetting>().insertStatic(message, key(0xf61));
    EXPECT_EQ(Oblivion::resistedWeaponMessage(store), effect.mFullName);
}

TEST(OblivionDialogueMenu, SneakHudUsesBothInstalledPhrasesAndOnlyReportsBonuses)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::string_view mStart = "Sneak attack for";
        std::string_view mEnd = "x damage!";
        std::string_view getGameSettingString(std::string_view id, std::string_view fallback) override
        {
            if (id == "Interface:SneakAttack")
                return mStart;
            return id == "Interface:SneakDamage" ? mEnd : fallback;
        }
    } windows;
    std::vector<std::string> messages;
    windows.mMessageCallback = [&](std::string_view label, MWGui::ShowInDialogueMode mode) {
        EXPECT_EQ(mode, MWGui::ShowInDialogueMode_Never);
        messages.emplace_back(label);
    };
    MenuFixture f;
    f.mFixture.mEnvironment.setWindowManager(windows);
    Oblivion::notifySneakAttack(1);
    Oblivion::notifySneakAttack(std::numeric_limits<float>::quiet_NaN());
    Oblivion::notifySneakAttack(2);
    windows.mStart = "Sneak attack for ";
    Oblivion::notifySneakAttack(6);
    windows.mStart = {};
    Oblivion::notifySneakAttack(4);
    windows.mStart = "Sneak attack for";
    windows.mEnd = {};
    Oblivion::notifySneakAttack(3);
    EXPECT_EQ(messages, (std::vector<std::string>{ "Sneak attack for 2x damage!", "Sneak attack for 6x damage!" }));
}

TEST(OblivionDialogueMenu, ScriptAutosaveWaitsForSaveableUiAndRetainsTheOwningGame)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool mAllowed = false;
        bool isSavingAllowed() const override { return mAllowed; }
        std::string_view getGameSettingString(std::string_view id, std::string_view fallback) override
        {
            return id == "Interface:Autosaving" ? "pending" : fallback;
        }
    } windows;
    int notices = 0;
    windows.mMessageCallback = [&](std::string_view label, MWGui::ShowInDialogueMode mode) {
        EXPECT_EQ(label, "pending");
        EXPECT_EQ(mode, MWGui::ShowInDialogueMode_Never);
        ++notices;
    };
    MenuFixture f;
    f.mFixture.mEnvironment.setWindowManager(windows);
    struct Saver : MWState::StateManager
    {
        using MWState::StateManager::StateManager;
        std::vector<std::string> mSaves;
        bool canQuickSave(const MWBase::World&) const override { return true; }
        void quickSave(std::string name) override
        {
            ADD_FAILURE() << "Deferred save repeated the announcement for " << name;
            MWState::StateManager::quickSave(std::move(name));
        }
        void saveGame(std::string_view name, const MWState::Slot*) override { mSaves.emplace_back(name); }
    } saver(f.mFixture.mDirectory / "autosave-test", {"headless.esm"});
    f.mFixture.mEnvironment.setStateManager(saver);
    auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
    ObScript::RuntimeContext context;
    saver.resumeGame();
    scripts.call("Autosave", {}, {}, context, {});
    scripts.call("Autosave", {}, {}, context, {});
    EXPECT_EQ(notices, 1);
    saver.update(0);
    EXPECT_TRUE(saver.mSaves.empty());
    auto retained = saver.retainRuntime();
    ASSERT_TRUE(retained.detach());
    windows.mAllowed = true;
    saver.update(0);
    EXPECT_TRUE(saver.mSaves.empty());
    ASSERT_TRUE(retained.restore());
    saver.update(0);
    EXPECT_EQ(saver.mSaves, (std::vector<std::string>{"Autosave"}));
    EXPECT_EQ(notices, 1);
    saver.update(0);
    EXPECT_EQ(saver.mSaves.size(), 1u);

    // A request from an incoming game cannot appear in the retained original.
    auto incoming = saver.retainRuntime();
    ASSERT_TRUE(incoming.detach());
    saver.resumeGame();
    saver.requestAutosave();
    ASSERT_TRUE(incoming.restore());
    saver.update(0);
    EXPECT_EQ(saver.mSaves.size(), 1u);

    struct RestoreSetting
    {
        bool mValue = Settings::saves().mAutosave;
        ~RestoreSetting() { Settings::saves().mAutosave.set(mValue); }
    } restoreSetting;
    Settings::saves().mAutosave.set(false);
    saver.requestAutosave();
    saver.update(0);
    EXPECT_EQ(notices, 1);
    EXPECT_EQ(saver.mSaves.size(), 1u);

    // Save on Travel can be enabled independently of the general
    // preference. The map has checked that option, but the write
    // must still wait for a saveable scene.
    using Source = MWBase::StateManager::AutosaveSource;
    windows.mAllowed = false;
    saver.requestAutosave(Source::Travel);
    saver.requestAutosave(Source::Travel);
    saver.update(0);
    EXPECT_EQ(notices, 2);
    EXPECT_EQ(saver.mSaves.size(), 1u);
    auto travelling = saver.retainRuntime();
    ASSERT_TRUE(travelling.detach());
    windows.mAllowed = true;
    ASSERT_TRUE(travelling.restore());
    saver.update(0);
    EXPECT_EQ(saver.mSaves.size(), 2u);

    // A script and a trip in the same frame still announce and
    // perform one save, even if only the trip remains enabled.
    Settings::saves().mAutosave.set(true);
    saver.requestAutosave();
    saver.requestAutosave(Source::Travel);
    saver.requestAutosave();
    Settings::saves().mAutosave.set(false);
    saver.update(0);
    saver.update(0);
    EXPECT_EQ(notices, 3);
    EXPECT_EQ(saver.mSaves, (std::vector<std::string>{ "Autosave", "Autosave", "Autosave" }));
}

TEST(OblivionDialogueMenu, CharacterGenerationHistoryClearsWithPlayer)
{
    MenuFixture f;
    auto& player = f.mFixture.mWorld.getPlayer();
    ESM4::CharacterGenerationState state;
    state.mTracking = true;
    state.mRecommendedClass = key(0x822);
    Oblivion::playerState(player).setCharacterGenerationState(state);
    player.clear();
    EXPECT_FALSE(Oblivion::playerState(player).getCharacterGenerationState());
}

namespace
{
    std::string switchRecords(bool enableParents = false, const std::string& switchScript = {})
    {
        const std::array<std::uint32_t, 6> local{1, 0, 0, 0, 1, 0};
        const std::array<float, 6> position{};
        const auto children = [](unsigned kind, const std::string& data, unsigned label = 0xb04) {
            return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
                + bytes(label) + bytes(kind) + bytes(0u) + data;
        };
        const auto placed = [&](unsigned id, unsigned parent, unsigned flags, bool disabled) {
            auto data = sub(ESM::fourCC("EDID"), std::string("EnableChild") + std::to_string(id) + '\0')
                + sub(ESM::fourCC("NAME"), bytes(0xb00u)) + sub(ESM::fourCC("DATA"), bytes(position));
            if (parent) data += sub(ESM::fourCC("XESP"), bytes(parent) + bytes(flags));
            auto result = record(ESM4::REC_REFR, id, data);
            if (disabled) result.replace(8, 4, bytes(std::uint32_t{ESM4::Rec_Disabled}));
            return result;
        };
        auto switchRef = record(ESM4::REC_REFR, 0xb02, sub(ESM::fourCC("EDID"), std::string("TestSwitchRef\0", 14))
            + sub(ESM::fourCC("NAME"), bytes(0xb00u)) + sub(ESM::fourCC("DATA"), bytes(position))
            + (enableParents ? sub(ESM::fourCC("XESP"), bytes(0xa00u) + bytes(0xc6e000u)) : std::string{}));
        if (enableParents) switchRef.replace(8, 4, bytes(std::uint32_t{ESM4::Rec_Disabled}));
        const auto extras = enableParents ? placed(0xb06, 0xa00, 0xc6e001, false)
            + placed(0xb07, 0xb06, 1, true)
            + record(ESM4::REC_ACHR, 0xb08, sub(ESM::fourCC("NAME"), bytes(0x800u))
                + sub(ESM::fourCC("DATA"), bytes(position))
                + sub(ESM::fourCC("XESP"), bytes(0xa00u) + bytes(0u)))
            : std::string{};
        return record(ESM4::REC_ACTI, 0xb00, sub(ESM::fourCC("EDID"), std::string("TestSwitchBase\0", 15))
                + sub(ESM::fourCC("SCRI"), bytes(0xb01u)))
            + record(ESM4::REC_SCPT, 0xb01, sub(ESM::fourCC("EDID"), std::string("TestSwitchScript\0", 17))
                + sub(ESM::fourCC("SLSD"), bytes(local)) + sub(ESM::fourCC("SCVR"), std::string("calls\0", 6))
                + sub(ESM::fourCC("SCTX"), switchScript.empty() ? "scn TestSwitchScript\nshort calls\nbegin onActivate\n"
                    "if IsActionRef TutorialUserRef == 1\nset calls to calls + 1\nendif\nend\n" : switchScript))
            + children(0, record(ESM4::REC_CELL, 0xb04, sub(ESM::fourCC("EDID"), std::string("SwitchTestRoom\0", 15))
                + sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior})))
            + children(6, children(9, switchRef + extras
            + record(ESM4::REC_ACHR, 0xa00, sub(ESM::fourCC("EDID"), std::string("TutorialUserRef\0", 16))
                + sub(ESM::fourCC("NAME"), bytes(0x800u)) + sub(ESM::fourCC("DATA"), bytes(position))))), ESM4::REC_CELL)
            + record(ESM4::REC_PACK, 0xb03, sub(ESM::fourCC("EDID"), std::string("UseSwitch\0", 10))
                + sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{char(8), char(0xff), char(0), char(20)})
                + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                + sub(ESM::fourCC("PLDT"), bytes(0u) + bytes(0xb02u) + bytes(0u))
                + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0xb02u) + bytes(1u)));
    }

    struct SwitchFixture
    {
        TestingOpenMW::NativeWorldFixture mFixture;
        MWWorld::Ptr mActor, mSwitch;

        bool initializePlayer()
        {
            auto player = *mActor.get<ESM4::Npc>()->mBase;
            player.mId = { 7, player.mId.mContentFile + 1 };
            player.mFormKey = ESM::FormKey::content("Oblivion.esm", 7);
            mFixture.mWorld.getStore().getWritable<ESM4::Npc>().insertStatic(player, player.mFormKey);
            return MWWorld::Game::initializePlayerActor(mFixture.mWorld);
        }

        explicit SwitchFixture(bool shifted = false, bool enableParents = false,
            const std::string& extraRecords = {}, unsigned extraCount = 0, bool selectPackage = true,
            const std::string& actorScript = {}, const std::string& switchScript = {})
            : mFixture(shifted, false, !actorScript.empty(), actorScript, {}, switchRecords(enableParents, switchScript) + extraRecords,
                (enableParents ? 9 : 6) + extraCount)
        {
            auto& world = mFixture.mWorld;
            auto& store = world.getStore();
            MWClass::Npc::registerSelf();
            MWClass::OblivionNpc::registerSelf();
            MWClass::ESM4Activator::registerSelf();
            world.setupPlayer();
            auto npc = *store.search<ESM4::Npc>(key(0x800));
            const auto file = npc.mId.mContentFile;
            ESM4::Race race{};
            race.mId = {0x810, file};
            race.mAttribMale = {40,40,40,40,40,40,40,40};
            race.mAttribFemale = race.mAttribMale;
            store.getWritable<ESM4::Race>().insertStatic(race, key(0x810));
            npc.mRace = race.mId;
            store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            ESM4::Class cls{};
            cls.mId = {0xb05, file};
            cls.mData.mFavoredAttributes = {0, 1};
            for (std::size_t i = 0; i < 7; ++i) cls.mData.mMajorSkills[i] = 12 + i;
            store.getWritable<ESM4::Class>().insertStatic(cls, key(0xb05));
            ESM::Race sharedRace;
            sharedRace.blank();
            sharedRace.mId = ESM::RefId(race.mId);
            store.getWritable<ESM::Race>().insertStatic(sharedRace);
            ESM::Class sharedClass;
            sharedClass.blank();
            sharedClass.mId = ESM::RefId(cls.mId);
            store.getWritable<ESM::Class>().insertStatic(sharedClass);
            auto playerBase = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
            playerBase.mRace = ESM::RefId(race.mId);
            playerBase.mClass = ESM::RefId(cls.mId);
            auto prepared = store.preparePlayerRecord(playerBase);
            world.getPlayer().set(prepared.commit());
            auto& cell = world.getWorldModel().getCell(ESM::RefId(ESM::FormId{0xb04, file}));
            world.getPlayer().setCell(&cell);
            cell.forEach([&](const MWWorld::Ptr& ptr) {
                if (ptr.getCellRef().getFormKey() != key(0xa00))
                    return true;
                mActor = ptr;
                return false;
            }, true);
            const auto* base = store.search<ESM4::Activator>(key(0xb00));
            mSwitch = cell.getPtr(ESM::RefId(base->mId));
            if (mActor.isEmpty() || mSwitch.isEmpty()) throw std::runtime_error("missing switch fixture");
            world.getWorldModel().registerPtr(mActor);
            world.getWorldModel().registerPtr(mSwitch);
            if (!MWWorld::Game::activateActor(world, mActor)) throw std::runtime_error("cannot activate switch user");
            if (!selectPackage) return;
            auto& ai = *MWMechanics::packageService(world);
            if (!ai.addScriptPackage(mActor, key(0xb03))) throw std::runtime_error("missing switch package");
            auto state = capture();
            for (auto& row : state.mActorAi)
                if (row.mActor == key(0xa00)) row.mPhase = ESM4::PackagePhase::Act;
            ai.restore(state);
        }
        ESM4::RuntimeState capture()
        {
            ESM4::RuntimeState state;
            state.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
            state.mPlayer.mCell = key(0xb04);
            state.mPlayer.mRace = key(0x810);
            state.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class", 1);
            MWMechanics::packageService(mFixture.mWorld)->capture(state);
            return state;
        }
        int calls()
        {
            return MWWorld::scriptHost(mFixture.mWorld)->scriptVariable(key(0xb02), 1).value_or(0);
        }
        std::int64_t defaultActions()
        {
            const auto* state = MWWorld::Game::findSavedReference(mFixture.mWorld, key(0xb02));
            if (!state)
                return 0;
            const auto it = state->mCustomState.find("activation_count");
            return it == state->mCustomState.end() ? 0 : std::get<std::int64_t>(it->second);
        }
        void ready()
        {
            auto& ai = *MWMechanics::packageService(mFixture.mWorld);
            for (int i = 0; i < 20; ++i) ai.update(mActor, .1f, true);
        }
    };
}

TEST(OblivionTutorialAction, ScriptCanPlayAndStopAMagicEffectVisualOnThePlayer)
{
    SwitchFixture f(false, false, {}, 0, false);
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto player = ESM::FormKey::dynamic("player", 1);
    const ObScript::Value target = ObScript::ReferenceValue{player, "Player"};
    constexpr auto shieldCode = ESM::fourCC("SHLD");
    ESM4::EffectSetting effect{};
    effect.mId = {0xe20, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile};
    effect.mFormKey = key(0xe20);
    effect.mEffectCode = shieldCode;
    constexpr std::string_view model = "MagicEffects\\Alteration.nif";
    effect.mSubRecords.push_back({ESM::fourCC("MODL"), false, {model.begin(), model.end()}});
    world.getStore().getWritable<ESM4::EffectSetting>().insertStatic(effect, effect.mFormKey);

    ObScript::RuntimeContext context;
    context.mSelf = f.mSwitch.getCellRef().getFormKey();
    const std::vector<ObScript::Value> arguments{std::int64_t{shieldCode}};
    EXPECT_NO_THROW(scripts.call("PME", target, arguments, context, {}));
    EXPECT_NO_THROW(scripts.call("PlayMagicEffectVisuals", target, {std::int64_t{shieldCode}, 0.5}, context, {}));
    EXPECT_NO_THROW(scripts.call("SME", target, arguments, context, {}));
    EXPECT_EQ(ObScript::asInteger(scripts.call("HasMagicEffect", target, arguments, context, {})), 0);
}

TEST(OblivionTutorialAction, GetDistanceOnlyTriggersInsideTheMarkersCoordinateSpace)
{
    const auto otherRoom = cellGroup(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xe40,
        sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))));
    SwitchFixture f(false, false, otherRoom, 1, false, {},
        "scn TestSwitchScript\nshort calls\nbegin onActivate\n"
        "if GetDistance player <= 700\nset calls to calls + 1\nendif\nend\n");
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto player = world.getPlayerPtr();
    player.getRefData().setPosition(f.mSwitch.getRefData().getPosition());
    ASSERT_TRUE(scripts.dispatchObjectEvent(f.mSwitch, "onactivate", player));
    ASSERT_EQ(f.calls(), 1);

    const ESM::FormKeyResolver resolver(world.getContentFiles());
    auto& other = world.getWorldModel().getCell(ESM::RefId(*resolver.toFormId(key(0xe40))));
    world.getPlayer().setCell(&other);
    ASSERT_TRUE(scripts.dispatchObjectEvent(f.mSwitch, "onactivate", world.getPlayerPtr()));
    EXPECT_EQ(f.calls(), 1);
    world.getPlayer().setCell(f.mSwitch.getCell());
    ASSERT_TRUE(scripts.dispatchObjectEvent(f.mSwitch, "onactivate", world.getPlayerPtr()));
    EXPECT_EQ(f.calls(), 2);
}

TEST(OblivionTutorialAction, GetDistanceUsesTheOffscreenActorsSimulatedPositionAndCell)
{
    const auto otherRoom = cellGroup(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xe40,
        sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ ESM4::CELL_Interior }))));
    SwitchFixture f(false, false, otherRoom, 1, true, {},
        "scn TestSwitchScript\nshort calls\nbegin onActivate\n"
        "if GetDistance TutorialUserRef < 300\nset calls to calls + 1\nendif\nend\n");
    auto& world = f.mFixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    auto& scripts = *MWWorld::scriptHost(world);
    auto saved = f.capture();
    const auto actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(actor, saved.mActorAi.end());
    const auto switchPosition = f.mSwitch.getRefData().getPosition();
    auto realizedPosition = switchPosition;
    realizedPosition.pos[0] += 1000;
    f.mActor.getRefData().setPosition(realizedPosition);

    actor->mTier = ESM4::ProcessTier::Low;
    actor->mCell = actor->mLastValidCell = key(0xb04);
    actor->mLastValidPosition = switchPosition;
    actor->mLastValidPosition.pos[0] += 50;
    ai.restore(saved);
    ASSERT_TRUE(scripts.dispatchObjectEvent(f.mSwitch, "onactivate", world.getPlayerPtr()));
    EXPECT_EQ(f.calls(), 1);
    EXPECT_EQ(f.mActor.getRefData().getPosition(), realizedPosition);

    actor->mCell = actor->mLastValidCell = key(0xe40);
    ai.restore(saved);
    ASSERT_TRUE(scripts.dispatchObjectEvent(f.mSwitch, "onactivate", world.getPlayerPtr()));
    EXPECT_EQ(f.calls(), 1);
}

TEST(OblivionTutorialAction, DialogueGameHourKeepsItsFractionAcrossTheAmbushThreshold)
{
    const auto global = record(ESM4::REC_GLOB, 0xe42,
        sub(ESM::fourCC("EDID"), std::string("GameHour\0", 9))
        + sub(ESM::fourCC("FNAM"), "s") + sub(ESM::fourCC("FLTV"), bytes(0.f)));
    SwitchFixture f(true, false, global, 1, false);
    auto& world = f.mFixture.mWorld;
    ESM4::PackageCondition condition{};
    condition.mFunction = 74; // GetGlobalValue
    condition.mParameter1.mReferenceKey = key(0xe42);
    condition.mOperator = ESM4::ConditionOperator::Greater;
    condition.mComparisonValue = 2.f;

    ASSERT_EQ(world.getGlobalVariableType(MWWorld::Globals::sGameHour), 's');
    for (const float hour : {1.75f, 2.f, 2.25f})
    {
        world.setGlobalFloat(MWWorld::Globals::sGameHour, hour);
        EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(f.mActor,
            world.getPlayerPtr(), std::span(&condition, 1)),
            hour > 2.f ? ESM4::ConditionResult::True : ESM4::ConditionResult::False);
    }
}

TEST(OblivionTutorialAction, FreshOffscreenActorsSpreadWorkAndRestoreTheirDeadlines)
{
    std::string actors;
    for (unsigned id = 0xe00; id < 0xe20; ++id)
        actors += record(ESM4::REC_ACHR, id, sub(ESM::fourCC("NAME"), bytes(0x800u))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})));
    const auto extra = cellGroup(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xe40,
        sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))))
        + cellGroup(6, 0xe40, cellGroup(9, 0xe40, actors));
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted, false, extra, 33, false);
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        ai.updateUnloaded(.016f);
        unsigned selected = 0;
        for (unsigned id = 0xe00; id < 0xe20; ++id)
        {
            ASSERT_NE(ai.state(key(id)), nullptr);
            selected += ai.state(key(id))->mSelectionGeneration != 0;
        }
        EXPECT_GT(selected, 0u);
        EXPECT_LT(selected, 32u); // Startup work must not share one frame.
        ai.updateUnloaded(.25f);
        std::map<ESM::FormKey, float> deadlines;
        for (unsigned id = 0xe00; id < 0xe20; ++id)
        {
            EXPECT_NE(ai.state(key(id))->mSelectionGeneration, 0u); // No starvation.
            deadlines.emplace(key(id), ai.state(key(id))->mNextLowProcessTick);
        }
        const auto saved = ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary());
        ai.clear();
        ai.restore(saved);
        for (const auto& [actor, deadline] : deadlines)
            EXPECT_EQ(ai.state(actor)->mNextLowProcessTick, deadline);
    }
}

TEST(OblivionTutorialAction, ScriptedActivationHonorsActivatorAndRunScriptArguments)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted, false, {}, 0, false);
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = key(0xb02);
        context.mActionReference = ESM::FormKey::dynamic("player", 1);
        const ObScript::ReferenceValue actor{key(0xa00), "user"};
        // Explicit reference overrides the callback's Player action reference.
        scripts.call("Activate", {}, {actor, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 1);
        scripts.call("Activate", {}, {actor, std::int64_t(0)}, context, {});
        scripts.call("Activate", {}, {actor}, context, {});
        EXPECT_EQ(f.calls(), 1);
        context.mActionReference = key(0xa00);
        scripts.call("Activate", {}, {ObScript::ReferenceValue{{}, "null"}, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 2);
        scripts.call("Activate", ObScript::ReferenceValue{{}, "null"}, {actor, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 2); // A null parent ends the chain instead of targeting self.
    }
}

TEST(OblivionTutorialAction, ScriptedTrapActivatorCanBeANonActorAndDefaultActivationDoesNotRecurse)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted, false, {}, 0, false, {},
            "scn TestSwitchScript\nshort calls\nbegin onActivate\n"
            "if IsActionRef TestSwitchRef == 1\nset calls to calls + 1\nendif\n"
            "Activate\nend\n");
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = key(0xa00);
        context.mActionReference = ESM::FormKey::dynamic("player", 1);
        const ObScript::ReferenceValue wire{key(0xb02), "wire"};
        scripts.call("Activate", wire, {wire, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 1);
        scripts.call("Activate", wire, {wire, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 2);
    }
}

TEST(OblivionTutorialAction, DefaultPlayerActivationInsideOnActivateDoesNotReenterScript)
{
    for (bool shifted : {false, true})
    {
        TestingOpenMW::InventoryWindowManager windows;
        windows.mMessageCallback = [](std::string_view text, MWGui::ShowInDialogueMode) {
            ADD_FAILURE() << "Unexpected switch notification " << text;
        };
        SwitchFixture f(shifted, false, {}, 0, false, {},
            "scn TestSwitchScript\nshort calls\nbegin onActivate\n"
            "set calls to calls + 1\nActivate\nend\n");
        f.mFixture.mEnvironment.setWindowManager(windows);
        f.mFixture.mWorld.initializePhysics(new osg::Group);
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = key(0xb02);
        const ObScript::ReferenceValue player{ESM::FormKey::dynamic("player", 1), "player"};
        scripts.call("Activate", {}, {player, std::int64_t(1)}, context, {});
        EXPECT_EQ(f.calls(), 1);
        EXPECT_EQ(f.defaultActions(), 1);
        scripts.call("Activate", {}, {player, std::int64_t(0)}, context, {});
        EXPECT_EQ(f.calls(), 1);
        EXPECT_EQ(f.defaultActions(), 2);
        // The Black Door calls Activate from GameMode after its password prompt.
        // By then the OnActivate callback and its action reference are gone.
        scripts.call("Activate", {}, {}, context, {});
        EXPECT_EQ(f.calls(), 1);
        EXPECT_EQ(f.defaultActions(), 3);
    }
}

TEST(OblivionGate, PlayerGateClosuresCountEachLinkedGateOnce)
{
    ESM4::RuntimeState runtime;
    const auto key = ESM4::playerMiscStatKey(ESM4::MiscStat::GatesShut);
    runtime.mPlayer.mActorValues[key] = 3;
    ESM4::RuntimeReferenceState gate;
    MWWorld::finishPlayerGateClosure(gate, &runtime);
    EXPECT_TRUE(MWWorld::needsOblivionGateCollapse(gate));
    EXPECT_EQ(runtime.mPlayer.mActorValues.at(key), 4);
    auto loaded = runtime;
    auto restoredGate = gate;
    MWWorld::finishPlayerGateClosure(restoredGate, &loaded);
    EXPECT_EQ(loaded.mPlayer.mActorValues.at(key), 4);
    ESM4::RuntimeReferenceState next;
    MWWorld::finishPlayerGateClosure(next, &loaded);
    EXPECT_EQ(loaded.mPlayer.mActorValues.at(key), 5);
}

TEST(OblivionGate, DestroyedGateReplacesOldIdleAndNeverRestartsTheRemovalGroup)
{
    ESM4::RuntimeReferenceState gate;
    gate.mCustomState["obscript.animation_group"] = std::string("specialidle");
    EXPECT_FALSE(MWWorld::needsOblivionGateCollapse(gate));
    gate.mCustomState["obscript.destroyed"] = true;
    EXPECT_TRUE(MWWorld::needsOblivionGateCollapse(gate));
    gate.mCustomState["obscript.animation_group"] = std::string("unequip");
    for (bool playing : {true, false})
    {
        gate.mCustomState["obscript.animation_playing"] = playing;
        EXPECT_FALSE(MWWorld::needsOblivionGateCollapse(gate));
    }
}

TEST(OblivionGate, FindsOnlyAnUnambiguousReciprocalExitFromTheConnectedPlane)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& store = fixture.mWorld.getStore();
    const auto id = [](uint32_t n) { return ESM::FormId{n, 0}; };
    ESM4::World plane{};
    plane.mId = id(0xe00);
    plane.mWorldFlags = ESM4::World::WLD_Oblivion;
    store.getWritable<ESM4::World>().insertStatic(plane, key(0xe00));
    const auto cell = [&](uint32_t n, uint32_t parent) {
        ESM4::Cell c{};
        c.mId = ESM::RefId(id(n));
        c.mFormKey = key(n);
        if (!parent)
            c.mCellFlags = ESM4::CELL_Interior;
        else
        {
            c.mParent = ESM::RefId(id(parent));
            c.mParentKey = key(parent);
        }
        store.getWritable<ESM4::Cell>().insertStatic(c, key(n));
        return c;
    };
    const auto tower = cell(0xe10, 0);
    cell(0xe11, 0xe00);
    cell(0xe12, 0xe00);
    const auto outside = cell(0xe13, 0xe01);
    ESM4::Door gate{};
    gate.mId = id(0xe20);
    gate.mDoorFlags = ESM4::Door::Flag_OblivionGate;
    store.getWritable<ESM4::Door>().insertStatic(gate, key(0xe20));
    ESM4::Door ordinary{};
    ordinary.mId = id(0xe21);
    store.getWritable<ESM4::Door>().insertStatic(ordinary, key(0xe21));
    const auto door = [&](uint32_t n, uint32_t owner, uint32_t dest, uint32_t base = 0xe20) {
        ESM4::Reference ref{};
        ref.mId = id(n);
        ref.mFormKey = key(n);
        ref.mBaseKey = key(base);
        ref.mParentKey = key(owner);
        ref.mDoor.destDoor = id(dest);
        store.getWritable<ESM4::Reference>().insertStatic(ref, key(n));
    };
    door(0xe30, 0xe10, 0xe31);
    door(0xe31, 0xe11, 0xe30);
    door(0xe36, 0xe12, 0xe37);
    door(0xe37, 0xe13, 0xe36, 0xe21);
    door(0xe32, 0xe12, 0xe33, 0xe21);
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, tower), nullptr);
    // Two city gates offer the same plane. Only the city that was paired on entry owns this exit.
    door(0xe40, 0xe12, 0);
    door(0xe41, 0xe13, 0);
    door(0xe42, 0xe13, 0);
    ESM4::RuntimeState saved;
    for (const auto city : {0xe41, 0xe42})
    {
        auto& state = saved.mReferences.emplace_back();
        state.mKey = key(city);
        state.mCustomState["native.oblivion_gate.partner"] = key(0xe40).serialize();
        state.mCustomState["obscript.destroyed"] = city == 0xe41;
    }
    const auto* paired = MWWorld::findOblivionGateExit(store, tower, &saved);
    ASSERT_NE(paired, nullptr);
    EXPECT_EQ(paired->mFormKey, key(0xe40));
    const auto* city = MWWorld::pairedOblivionGate(store, &saved, *paired);
    ASSERT_NE(city, nullptr);
    EXPECT_EQ(city->mFormKey, key(0xe42));
    const auto cave = cell(0xe14, 0);
    door(0xe43, 0xe12, 0, 0xe21);
    door(0xe44, 0xe14, 0, 0xe21);
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, cave, &saved), nullptr);
    saved.mReferences.back().mCustomState["native.oblivion_gate.door." + key(0xe43).serialize()]
        = key(0xe44).serialize();
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, cave, &saved), paired);
    saved.mReferences.back().mCustomState["obscript.destroyed"] = true;
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, tower, &saved), nullptr);

    EXPECT_EQ(MWWorld::findOblivionGateExit(store, cave, &saved), nullptr);

    door(0xe33, 0xe13, 0xe32);
    const auto* exit = MWWorld::findOblivionGateExit(store, tower);
    ASSERT_NE(exit, nullptr);
    EXPECT_EQ(exit->mFormKey, key(0xe32));
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, outside), nullptr);
    door(0xe34, 0xe11, 0xe35);
    door(0xe35, 0xe13, 0xe34);
    EXPECT_EQ(MWWorld::findOblivionGateExit(store, tower), nullptr);
}

TEST(OblivionTutorialAction, UngroupedAnimationPollTracksLivePlayGroupCompletion)
{
    struct Playback : MWMechanics::MechanicsManager
    {
        bool mPlaying = false;
        bool playAnimationGroup(const MWWorld::Ptr&, std::string_view group, int, uint32_t, bool) override
        {
            if (group == "unequip")
                mPlaying = true;
            return group == "unequip" || group == "open";
        }
        bool checkAnimationPlaying(const MWWorld::Ptr&, std::string_view group) override
        {
            return (group.empty() || group == "unequip") && mPlaying;
        }
    } playback;
    SwitchFixture fixture;
    fixture.mFixture.mEnvironment.setMechanicsManager(playback);
    auto& scripts = *MWWorld::scriptHost(fixture.mFixture.mWorld);
    ObScript::RuntimeContext context;
    context.mSelf = fixture.mSwitch.getCellRef().getFormKey();
    const auto poll = [&] { return ObScript::asInteger(scripts.call("IsAnimPlaying", {}, {}, context, {})); };
    EXPECT_EQ(poll(), 0);
    scripts.call("PlayGroup", ObScript::ReferenceValue{}, {std::string("unequip"), std::int64_t(0)}, context, {});
    scripts.call("PlayGroup", {}, {std::string("open"), std::int64_t(0)}, context, {});
    EXPECT_EQ(poll(), 1);
    EXPECT_EQ(ObScript::asInteger(scripts.call("IsAnimPlaying", {}, {std::string("open")}, context, {})), 0);
    playback.mPlaying = false;
    EXPECT_EQ(poll(), 0);
}

TEST(OblivionTutorialAction, IdlePollTracksSelectedIdlePlayback)
{
    struct Playback : MWMechanics::MechanicsManager
    {
        bool mSpecialIdlePlaying = true;
        bool checkAnimationPlaying(const MWWorld::Ptr&, std::string_view group) override
        {
            return group == "idle" || (group == "specialidle_aware" && mSpecialIdlePlaying);
        }
    } playback;
    SwitchFixture f(false, false, {}, 0, false);
    f.mFixture.mEnvironment.setMechanicsManager(playback);
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    ObScript::RuntimeContext context;
    context.mSelf = f.mActor.getCellRef().getFormKey();
    const auto poll = [&] { return ObScript::asInteger(scripts.call("IsIdlePlaying", {}, {}, context, {})); };

    scripts.persistAnimationState(context.mSelf, "idle", 0, true, false);
    EXPECT_EQ(poll(), 0);

    auto saved = MWWorld::Game::captureRuntimeState(world);
    auto reference = std::ranges::find(saved.mReferences, context.mSelf, &ESM4::RuntimeReferenceState::mKey);
    ASSERT_NE(reference, saved.mReferences.end());
    reference->mCustomState["obscript.animation_group"] = std::string("specialidle_aware");
    reference->mCustomState["obscript.selected_idle_group"] = std::string("specialidle_aware");
    TestingOpenMW::readNativeSnapshot(f.mFixture, saved);
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));

    EXPECT_EQ(poll(), 1);
    playback.mSpecialIdlePlaying = false;
    EXPECT_EQ(poll(), 0);
    playback.mSpecialIdlePlaying = true;
    scripts.persistAnimationState(context.mSelf, "specialidle_aware", 0, true, true);
    EXPECT_EQ(poll(), 0);
}

TEST(OblivionTutorialAction, MagicEffectHitReturnStopsTheLaterCatchAllBlock)
{
    const auto fire = record(ESM4::REC_MGEF, 0xe45,
        sub(ESM::fourCC("EDID"), std::string("FIDG\0", 5)) + sub(ESM::fourCC("DATA"), std::string(64, '\0')));
    const auto frost = record(ESM4::REC_MGEF, 0xe46,
        sub(ESM::fourCC("EDID"), std::string("FRDG\0", 5)) + sub(ESM::fourCC("DATA"), std::string(64, '\0')));
    SwitchFixture fixture(true, false, fire + frost, 2, false, {},
        "scn TestSwitchScript\nshort calls\nbegin OnMagicEffectHit FIDG\n"
        "set calls to calls + 1\nreturn\nend\nbegin OnMagicEffectHit\n"
        "set calls to calls + 10\nend\n");
    auto& scripts = *MWWorld::scriptHost(fixture.mFixture.mWorld);
    const auto target = fixture.mSwitch.getCellRef().getFormKey();
    const auto caster = ESM::FormKey::dynamic("player", 1);
    ASSERT_TRUE(scripts.dispatchObjectEvent(target, "onmagiceffecthit", caster, key(0xe45)));
    EXPECT_EQ(fixture.calls(), 1);
    ASSERT_TRUE(scripts.dispatchObjectEvent(target, "onmagiceffecthit", caster, key(0xe46)));
    EXPECT_EQ(fixture.calls(), 11);
}

TEST(OblivionMagicHit, DirectTouchMatchesTheWinningEffectOnAScriptedObject)
{
    const auto soulTrap = record(ESM4::REC_MGEF, 0xe45,
        sub(ESM::fourCC("EDID"), std::string("STRP\0", 5)) + sub(ESM::fourCC("DATA"), std::string(64, '\0')));
    SwitchFixture f(true, false, soulTrap, 1, false, {},
        "scn TestSwitchScript\nshort calls\nbegin OnMagicEffectHit STRP\n"
        "set calls to calls + 1\nreturn\nend\nbegin OnMagicEffectHit\n"
        "set calls to calls + 10\nend\n");
    auto& world = f.mFixture.mWorld;
    const auto player = world.getPlayerPtr();
    MWWorld::OblivionMagicHit{player, f.mSwitch, false, ESM::fourCC("STRP")}.notify(world);
    EXPECT_EQ(f.calls(), 1);
    MWWorld::OblivionMagicHit{player, f.mSwitch, false, ESM::fourCC("XXXX")}.notify(world);
    MWWorld::OblivionMagicHit{player, f.mSwitch}.notify(world);
    EXPECT_EQ(f.calls(), 1);
}

TEST(OblivionTutorialAction, UnsupportedMembraneVisualsDoNotBlockDefaultActivation)
{
    TestingOpenMW::InventoryWindowManager windows;
    windows.mMessageCallback = [](std::string_view text, MWGui::ShowInDialogueMode) {
        ADD_FAILURE() << "Unexpected switch notification " << text;
    };
    const auto shader = record(ESM4::REC_EFSH, 0xe00,
        sub(ESM::fourCC("EDID"), std::string("TestMembrane\0", 13))
        + sub(ESM::fourCC("DATA"), bytes(std::uint32_t{ESM4::EffectShaderData::NoParticles})
            + std::string(220, '\0')));
    SwitchFixture fixture(true, false, shader, 1, false, {},
        "scn TestSwitchScript\nref user\nref selfRef\nbegin onActivate\n"
        "set user to GetActionRef\nset selfRef to GetSelf\n"
        "user.pms TestMembrane\nselfRef.pms TestMembrane\nActivate\nend\n");
    auto& world = fixture.mFixture.mWorld;
    fixture.mFixture.mEnvironment.setWindowManager(windows);
    world.initializePhysics(new osg::Group);
    fixture.mSwitch.getClass().activate(fixture.mSwitch, world.getPlayerPtr())->execute(world.getPlayerPtr());
    EXPECT_EQ(fixture.defaultActions(), 1);
}

TEST(OblivionTutorialAction, PlacedSwitchUsesActualActorAndCommitsOnceAfterIteration)
{
    SwitchFixture f;
    auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
    f.ready();
    ASSERT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Wait);
    ASSERT_TRUE(ai.state(f.mActor)->mActionReserved);
    EXPECT_EQ(f.calls(), 0);
    const auto waiting = f.capture();
    ai.restore(waiting); // A pending timed action survives save-state restoration.
    ai.commitPendingTransitions();
    EXPECT_EQ(f.calls(), 1);
    EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Complete);
    ai.commitPendingTransitions();
    f.ready();
    ai.commitPendingTransitions();
    EXPECT_EQ(f.calls(), 1);
    const auto completed = f.capture();
    ai.restore(completed);
    ai.commitPendingTransitions();
    EXPECT_EQ(f.calls(), 1);
}

TEST(OblivionTutorialAction, LootContactDoesNotRequireMorrowindDiseaseCatalog)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        ASSERT_EQ(world.getGameProfile(), ESM::GameProfile::Oblivion);
        ASSERT_EQ(world.getStore().get<ESM::GameSetting>().search("fDiseaseXferChance"), nullptr);
        // ActionOpen runs this contact hook before publishing the container UI.
        // Original TES4 content has no Morrowind disease-transfer GMST.
        EXPECT_NO_THROW(MWMechanics::diseaseContact(world.getPlayerPtr(), f.mActor));
    }
}

TEST(OblivionTutorialAction, EnableSelectsTheActorsPackageBeforeTheScriptContinues)
{
    SwitchFixture f(false, false, {}, 0, false);
    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
    f.mFixture.mEnvironment.setMechanicsManager(mechanics);
    auto& world = f.mFixture.mWorld;
    world.initializePhysics(new osg::Group);
    auto& store = world.getStore();
    auto package = *store.search<ESM4::AIPackage>(key(0xb03));
    package.mPackageType = ESM4::AIPackageType::Travel;
    ESM4::PackageCondition condition{};
    condition.mFunction = 1; // GetDistance
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mParameter1.mReferenceKey = f.mSwitch.getCellRef().getFormKey();
    condition.mParameter1.mIsFormId = true;
    package.mCanonicalConditions = {condition};
    store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
    auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
    npc.mAIPackageKeys = {package.mFormKey};
    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));

    auto& scripts = *MWWorld::scriptHost(world);
    auto& ai = *MWMechanics::packageService(world);
    ObScript::RuntimeContext context;
    context.mSelf = f.mActor.getCellRef().getFormKey();
    scripts.call("Disable", {}, {}, context, {});
    ASSERT_FALSE(f.mActor.getRefData().isEnabled());
    scripts.call("Enable", {}, {}, context, {});
    ASSERT_TRUE(f.mActor.getRefData().isEnabled());
    ASSERT_EQ(ai.state(f.mActor)->mPackage, package.mFormKey);
    const auto generation = ai.state(f.mActor)->mSelectionGeneration;

    auto position = f.mSwitch.getRefData().getPosition();
    position.pos[0] += 100;
    f.mSwitch.getRefData().setPosition(position);
    scripts.call("Enable", {}, {}, context, {});
    EXPECT_EQ(ai.state(f.mActor)->mSelectionGeneration, generation);
    EXPECT_EQ(ai.state(f.mActor)->mPackage, package.mFormKey);
}

TEST(OblivionTutorialAction, RestoreResumesNeverSelectedActors)
{
    for (bool shifted : {false, true})
        for (bool highProcess : {false, true})
            for (bool legacyEmptyAction : {false, true})
            {
                SCOPED_TRACE(::testing::Message() << shifted << ":" << highProcess << ":" << legacyEmptyAction);
                SwitchFixture f(shifted, false, {}, 0, false);
                auto& world = f.mFixture.mWorld;
                auto npc = *world.getStore().search<ESM4::Npc>(key(0x800));
                npc.mAIPackageKeys = {key(0xb03)};
                world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
                auto& ai = *MWMechanics::packageService(world);
                auto saved = f.capture();
                auto actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
                ASSERT_NE(actor, saved.mActorAi.end());
                ASSERT_TRUE(actor->mPackage.isNull());
                ASSERT_EQ(actor->mSelectionGeneration, 0u);
                ASSERT_EQ(actor->mPhase, ESM4::PackagePhase::Select);
                // Older restores advanced an empty initial selection into Act.
                if (legacyEmptyAction) actor->mPhase = ESM4::PackagePhase::Act;
                ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
                // Promotion may first reconcile the saved low-process position.
                for (int step = 0; step < 2 && ai.state(f.mActor)->mPackage.isNull(); ++step)
                    ai.update(f.mActor, 1.f / 30.f, highProcess);
                ASSERT_EQ(ai.state(f.mActor)->mPackage, key(0xb03));
                EXPECT_EQ(ai.state(f.mActor)->mSource, ESM4::PackageSource::Base);
                EXPECT_GT(ai.state(f.mActor)->mSelectionGeneration, 0u);
            }
}

TEST(OblivionTutorialAction, FollowHoldsWithinAuthoredRangeAndRoutesToTheLeader)
{
    for (const bool shifted : {false, true})
        for (const bool high : {false, true})
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(high);
            const auto follow = record(ESM4::REC_PACK, 0xd60,
                sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{char(1), char(0xff), char(0), char(20)})
                + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0x14u) + bytes(350u)));
            SwitchFixture f(shifted, false, follow, 1, false);
            auto& world = f.mFixture.mWorld;
            MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
            f.mFixture.mEnvironment.setMechanicsManager(mechanics);
            world.initializePhysics(new osg::Group);
            auto pack = *world.getStore().search<ESM4::AIPackage>(key(0xd60));
            // Only Oblivion.esm:14 is a native Player alias; this fixture
            // is headless.esm, so bind its target to the runtime identity.
            pack.mTargetData.mReferenceKey = ESM::FormKey::dynamic("player", 1);
            world.getStore().getWritable<ESM4::AIPackage>().insertStatic(pack, key(0xd60));
            auto& ai = *MWMechanics::packageService(world);
            const auto initial = f.mActor.getRefData().getPosition().asVec3();
            ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd60)));
            EXPECT_EQ(ai.state(f.mActor)->mDestinationPosition.asVec3(), initial);
            for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
            EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Wait);
            EXPECT_EQ(f.mActor.getRefData().getPosition().asVec3(), initial);
            auto position = world.getPlayerPtr().getRefData().getPosition();
            position.pos[0] = 1000;
            world.getPlayerPtr().getRefData().setPosition(position);
            for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
            EXPECT_EQ(ai.state(f.mActor)->mDestinationPosition.asVec3(), position.asVec3());
            EXPECT_EQ(ai.state(f.mActor)->mTarget, ESM::FormKey::dynamic("player",1));
            EXPECT_EQ(ai.state(f.mActor)->mPackage, key(0xd60));
        }
}

TEST(OblivionTutorialAction, RemoveScriptPackageResumesAuthoredListAndContinuesOriginalResult)
{
    for (const bool shifted : {false, true})
        for (const bool hasBase : {false, true})
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(hasBase);
            const auto pack = [&](unsigned id, unsigned flags, char type) {
                return record(ESM4::REC_PACK, id,
                    sub(ESM::fourCC("PKDT"), bytes(flags) + std::string{type, char(0xff), char(0), char(20)})
                    + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                    + sub(ESM::fourCC("PLDT"), bytes(0u) + bytes(0xb02u) + bytes(0u)));
            };
            SwitchFixture f(shifted, false, pack(0xd60, 4, 9) + pack(0xd61, 0, 6), 2, false,
                "scn ActivationReceiver\nshort calls\nbegin onActivate\n"
                "RemoveScriptPackage\nEvaluatePackage\nset calls to calls + 1\nend\n");
            auto& world = f.mFixture.mWorld;
            auto npc = *world.getStore().search<ESM4::Npc>(key(0x800));
            npc.mAIPackageKeys = hasBase ? std::vector{key(0xd61)} : std::vector<ESM::FormKey>{};
            world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            auto& ai = *MWMechanics::packageService(world);
            ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd60)));
            ASSERT_EQ(ai.state(f.mActor)->mScriptPackage, key(0xd60));
            auto saved = f.capture();
            ai.restore(saved); // An override restored from a save is removable too.
            auto& scripts = *MWWorld::scriptHost(world);
            ASSERT_TRUE(scripts.dispatchObjectEvent(f.mActor, "onactivate"));
            EXPECT_EQ(scripts.scriptVariable(f.mActor.getCellRef().getFormKey(), 1), 1.f);
            ASSERT_TRUE(ai.state(f.mActor)->mScriptPackage.isNull());
            EXPECT_EQ(ai.state(f.mActor)->mPackage, hasBase ? key(0xd61) : ESM::FormKey{});
            const auto generation = ai.state(f.mActor)->mSelectionGeneration;
            ObScript::RuntimeContext context;
            context.mSelf = f.mActor.getCellRef().getFormKey();
            EXPECT_EQ(ObScript::asInteger(scripts.call("RemoveScriptPackage", {}, {}, context, {})), 0);
            EXPECT_EQ(ai.state(f.mActor)->mSelectionGeneration, generation);
            saved = f.capture();
            ai.restore(saved);
            EXPECT_TRUE(ai.state(f.mActor)->mScriptPackage.isNull());
            EXPECT_EQ(ai.state(f.mActor)->mPackage, hasBase ? key(0xd61) : ESM::FormKey{});
        }
}

TEST(OblivionTutorialAction, WaitingWanderReevaluatesHigherPriorityConditionalPackage)
{
    for (bool shifted : {false, true})
    {
        ESM4::AIPackage::CTDA condition{};
        condition.fnIndex = 1; // GetDistance the colocated switch == 0
        condition.param1 = 0xb02;
        const auto pack = [&](unsigned id, char type, const std::string& conditions) {
            return record(ESM4::REC_PACK, id,
                sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{type, char(0xff), char(0), char(20)})
                + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0xb02u) + bytes(200u)) + conditions);
        };
        SwitchFixture f(shifted, false, pack(0xd60, 0, sub(ESM::fourCC("CTDA"), bytes(condition)))
            + pack(0xd61, 5, {}), 2);
        auto& world = f.mFixture.mWorld;
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        f.mFixture.mEnvironment.setMechanicsManager(mechanics);
        world.initializePhysics(new osg::Group);
        auto npc = *world.getStore().search<ESM4::Npc>(key(0x800));
        npc.mAIPackageKeys = {key(0xd60), key(0xd61)};
        world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
        auto& ai = *MWMechanics::packageService(world);
        auto saved = f.capture();
        auto actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor, saved.mActorAi.end());
        actor->mScriptPackage = {};
        actor->mPackage = key(0xd61);
        actor->mPackageType = ESM4::AIPackageType::Wander;
        actor->mProcedure = ESM4::PackageProcedure::Wander;
        actor->mListIndex = 1;
        actor->mSource = ESM4::PackageSource::Base;
        actor->mPhase = ESM4::PackagePhase::Wait;
        actor->mDurationRemaining = 24;
        ai.restore(saved);
        // No explicit EvaluatePackage: normal updates must notice eligibility.
        for (int n = 0; n < 40 && ai.state(f.mActor)->mPackage != key(0xd60); ++n)
            ai.update(f.mActor, .05f, false);
        ASSERT_EQ(ai.state(f.mActor)->mPackage, key(0xd60));
    }
}

TEST(OblivionTutorialAction, FindActivatorPreservesPendingActionAndDispatchesOnce)
{
    for (const bool shifted : {false, true})
    {
        const auto find = record(ESM4::REC_PACK, 0xd60,
            sub(ESM::fourCC("EDID"), std::string("FindSwitch\0", 11))
            + sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{char(0), char(0xff), char(0), char(20)})
            + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
            + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0xb02u) + bytes(512u)));
        SwitchFixture f(shifted, false, find, 1);
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd60)));
        auto saved = f.capture();
        auto actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor, saved.mActorAi.end());
        actor->mPhase = ESM4::PackagePhase::Path;
        actor->mTarget = key(0xb02);
        actor->mTier = ESM4::ProcessTier::High;
        auto position = f.mActor.getRefData().getPosition();
        position.pos[0] = 100; // Outside path-arrival tolerance, inside activation range.
        f.mActor.getRefData().setPosition(position);
        actor->mLastValidPosition = position;
        ai.restore(saved);
        ai.update(f.mActor, .05f, true);
        ASSERT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Arrive);
        saved = f.capture();
        actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
        actor->mPhase = ESM4::PackagePhase::Act;
        actor->mTarget = key(0xb02);
        actor->mTier = ESM4::ProcessTier::Low;
        position.pos[0] = f.mFixture.mWorld.getMaxActivationDistance() + 32.f;
        ASSERT_LT(position.pos[0], 512.f);
        f.mActor.getRefData().setPosition(position);
        actor->mLastValidPosition = position;
        ai.restore(saved);
        ai.update(f.mActor, .05f, false);
        ai.commitPendingTransitions();
        ASSERT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Act);
        EXPECT_EQ(f.calls(), 0);
        saved = f.capture();
        actor = std::ranges::find(saved.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
        actor->mTier = ESM4::ProcessTier::High;
        auto interrupted = saved;
        auto retry = std::ranges::find(interrupted.mActorAi, key(0xa00), &ESM4::RuntimeActorAiState::mActor);
        retry->mPhase = ESM4::PackagePhase::Interrupted;
        retry->mInterruptionReason = "interrupted";
        ai.restore(interrupted);
        ai.update(f.mActor, .05f, true);
        EXPECT_NE(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Interrupted);
        EXPECT_EQ(ai.state(f.mActor)->mPackage, key(0xd60));
        EXPECT_EQ(f.calls(), 0);
        ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        ai.commitPendingTransitions();
        EXPECT_EQ(f.calls(), 1);
        EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Complete);
        ai.restore(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
        ai.commitPendingTransitions();
        EXPECT_EQ(f.calls(), 1);
    }
}

TEST(OblivionTutorialAction, SwitchDisabledOrMovedAfterReservationCannotActivate)
{
    for (const bool disabled : {false, true})
    {
        SwitchFixture f;
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        f.ready();
        if (disabled) f.mSwitch.getRefData().disable();
        else
        {
            auto position = f.mSwitch.getRefData().getPosition();
            position.pos[0] = 10000.f;
            f.mSwitch.getRefData().setPosition(position);
        }
        ai.commitPendingTransitions();
        EXPECT_EQ(f.calls(), 0);
        EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Interrupted);
    }
}

TEST(OblivionTutorialAction, PreviouslyUnresolvedSwitchRestartsWhenItsActualTargetIsAvailable)
{
    for (const auto reason : {"interrupted", "action-target-unresolved"})
    {
        SwitchFixture f;
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        auto state = f.capture();
        for (auto& row : state.mActorAi)
            if (row.mActor == key(0xa00))
            {
                row.mPhase = ESM4::PackagePhase::Interrupted;
                row.mInterruptionReason = reason;
            }
        ai.restore(state);
        // One fixed step proves restart. The real course covers locomotion.
        ai.update(f.mActor, 1.f / 30.f, true);
        EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Resolve);
        EXPECT_EQ(f.calls(), 0);
    }
}

namespace
{
    struct AnimatedDoorFixture : SwitchFixture
    {
        MWWorld::Ptr mDoor;
        explicit AnimatedDoorFixture(bool openByDefault = false)
        {
            auto& world = mFixture.mWorld;
            auto& store = world.getStore();
            MWClass::ESM4Door::registerSelf();
            const auto file = store.search<ESM4::Npc>(key(0x800))->mId.mContentFile;
            ESM4::Door base{};
            base.mId = {0xc00, file};
            store.getWritable<ESM4::Door>().insertStatic(base, key(0xc00));
            ESM4::Reference ref{};
            ref.mOpenByDefault = openByDefault;
            ref.mIsLocked = true;
            ref.mLockLevel = 100;
            ref.mId = {0xc01, file};
            ref.mFormKey = key(0xc01);
            ref.mBaseObj = base.mId;
            ref.mBaseKey = key(0xc00);
            ref.mParent = mActor.getCell()->getCell()->getId();
            ref.mParentKey = key(0xb04);
            store.getWritable<ESM4::Reference>().insertStatic(ref, ref.mFormKey);
            MWWorld::LiveCellRef<ESM4::Door> live(ref, store.search<ESM4::Door>(key(0xc00)));
            mDoor = MWWorld::Ptr(mActor.getCell()->insert(&live), mActor.getCell());
            world.getWorldModel().registerPtr(mDoor);
        }
        int query()
        {
            ObScript::RuntimeContext context;
            context.mSelf = key(0xc01);
            return ObScript::asInteger(MWWorld::scriptHost(mFixture.mWorld)->call(
                "GetOpenState", {}, {}, context, {}));
        }
    };
}

TEST(OblivionTutorialDoor, PlayerDoorClaimInheritsThePairedDoorFactionAndRank)
{
    AnimatedDoorFixture f;
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto source = *store.search<ESM4::Reference>(key(0xc01));
    const auto file = source.mId.mContentFile;
    ESM4::Faction faction{};
    faction.mId = {0xc02, file};
    faction.mFormKey = key(0xc02);
    store.getWritable<ESM4::Faction>().insertStatic(faction, faction.mFormKey);

    ESM4::Reference destination{};
    destination.mId = {0xc03, file};
    destination.mFormKey = key(0xc03);
    destination.mOwner = faction.mId;
    destination.mFactionRank = 1;
    store.getWritable<ESM4::Reference>().insertStatic(destination, destination.mFormKey);
    source.mDoor.destDoor = destination.mId;
    MWWorld::LiveCellRef<ESM4::Door> reference(source, store.search<ESM4::Door>(key(0xc00)));
    const MWWorld::Ptr door(&reference, f.mDoor.getCell());
    const auto player = world.getPlayerPtr();
    const auto playerKey = ESM::FormKey::dynamic("player", 1);
    const auto hasClaim = [&] { return MWWorld::oblivionPlayerHasDoorOwnershipClaim(world, door, player); };

    EXPECT_FALSE(hasClaim());
    ASSERT_TRUE(MWWorld::Game::setFactionRank(world, playerKey, faction.mFormKey, 0));
    EXPECT_FALSE(hasClaim());
    ASSERT_TRUE(MWWorld::Game::setFactionRank(world, playerKey, faction.mFormKey, 1));
    EXPECT_TRUE(hasClaim());
    door.getCellRef().setNativeOwnershipRank(2);
    EXPECT_FALSE(hasClaim());
    EXPECT_TRUE(door.getCellRef().isLocked());
}

TEST(OblivionTutorialDoor, ScriptDefaultOpenOverridesAuthoredDefaultIndependentlyOfCurrentPose)
{
    AnimatedDoorFixture fixture(true);
    auto& world = fixture.mFixture.mWorld;
    auto* scripts = MWWorld::scriptHost(world);
    ObScript::RuntimeContext context;
    context.mSelf = key(0xc01);
    const auto query = [&] { return ObScript::asInteger(scripts->call("GetDefaultOpen", {}, {}, context, {})); };
    EXPECT_EQ(query(), 1);
    const auto pose = fixture.query();
    scripts->call("SetDoorDefaultOpen", {}, { std::int64_t(0) }, context, {});
    EXPECT_EQ(query(), 0);
    EXPECT_EQ(fixture.query(), pose);
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto ref = std::find_if(saved.mReferences.begin(), saved.mReferences.end(),
        [&](const auto& r) { return r.mKey == context.mSelf; });
    ASSERT_NE(ref, saved.mReferences.end());
    EXPECT_FALSE(std::get<bool>(ref->mCustomState.at("obscript.door_default_open")));
}

TEST(OblivionTutorialDoor, ScriptRelockClosesOffscreenEmbeddedDoorAcrossRestart)
{
    AnimatedDoorFixture f(true);
    auto& world = f.mFixture.mWorld;
    ObScript::RuntimeContext context;
    context.mSelf = key(0xc01);
    auto* scripts = MWWorld::scriptHost(world);
    scripts->call("Unlock", {}, {}, context, {});
    ASSERT_EQ(f.query(), 1);
    scripts->call("Lock", {}, { std::int64_t(75) }, context, {});
    EXPECT_EQ(f.query(), 3);
    ASSERT_TRUE(f.mDoor.getCellRef().isLocked());
    EXPECT_EQ(f.mDoor.getCellRef().getLockLevel(), 75);
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    TestingOpenMW::readNativeSnapshot(f.mFixture, saved);
    MWWorld::Game::applyRuntimeState(world);
    EXPECT_EQ(f.query(), 3);
    EXPECT_TRUE(f.mDoor.getCellRef().isLocked());
    EXPECT_EQ(f.mDoor.getClass().getDoorState(f.mDoor), MWWorld::DoorState::Idle);
    scripts = MWWorld::scriptHost(world);
    scripts->call("Unlock", {}, {}, context, {});
    EXPECT_FALSE(f.mDoor.getCellRef().isLocked());
    EXPECT_EQ(f.query(), 3);
    EXPECT_EQ(ObScript::asInteger(scripts->call("GetDefaultOpen", {}, {}, context, {})), 1);
}

TEST(OblivionTutorialDoor, PendingOffscreenDoorMotionSurvivesSaveIndependentlyOfDefault)
{
    AnimatedDoorFixture f;
    auto& world = f.mFixture.mWorld;
    ObScript::RuntimeContext context;
    context.mSelf = key(0xc01);
    auto* scripts = MWWorld::scriptHost(world);
    scripts->call("SetDoorDefaultOpen", {}, { std::int64_t(1) }, context, {});

    const auto restore = [&](const ESM4::RuntimeState& snapshot) {
        TestingOpenMW::readNativeSnapshot(f.mFixture, snapshot);
        MWWorld::Game::applyRuntimeState(world);
    };

    const auto idle = MWWorld::Game::captureRuntimeState(world);
    scripts->call("SetOpenState", {}, { std::int64_t(1) }, context, {});
    const auto opening = MWWorld::Game::captureRuntimeState(world);
    restore(idle);
    EXPECT_EQ(f.query(), 3);
    restore(opening);
    EXPECT_EQ(f.query(), 2);
    EXPECT_TRUE(f.mDoor.getCellRef().isLocked());

    auto legacy = idle;
    const auto ref = std::find_if(legacy.mReferences.begin(), legacy.mReferences.end(),
        [&](const auto& r) { return r.mKey == context.mSelf; });
    ASSERT_NE(ref, legacy.mReferences.end());
    ASSERT_EQ(ref->mCustomState.erase("native.door.motion"), 1u);
    restore(legacy);
    EXPECT_EQ(f.query(), 3);
    ref->mCustomState["native.door.motion"] = std::int64_t(99);
    EXPECT_THROW(MWWorld::Game::prepareSaveState(world, legacy), std::invalid_argument);
}

TEST(OblivionMapTravel, ShowMapPersistsVisibilityAndTravelWithoutClearingAuthoredFlags)
{
    SwitchFixture f;
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto marker = *store.search<ESM4::Reference>(key(0xb02));
    marker.mIsMapMarker = true;
    marker.mMapMarkerFlags = 4;
    store.getWritable<ESM4::Reference>().insertStatic(marker, marker.mFormKey);
    auto* scripts = MWWorld::scriptHost(world);
    const ObScript::ReferenceValue target{ marker.mFormKey, {} };
    ObScript::RuntimeContext context;
    const auto flags = [&] { return MWWorld::oblivionMapMarkerFlags(marker, scripts->revealedMapMarkers()); };
    EXPECT_EQ(flags(), 4);
    scripts->call("ShowMap", {}, { target }, context, {});
    EXPECT_EQ(flags(), 5);
    scripts->call("ShowMap", {}, { target, std::int64_t(1) }, context, {});
    scripts->call("ShowMap", {}, { target, std::int64_t(0) }, context, {});
    EXPECT_EQ(flags(), 7);
    auto snapshot = MWWorld::Game::captureRuntimeState(world);
    TestingOpenMW::readNativeSnapshot(f.mFixture, snapshot);
    MWWorld::Game::applyRuntimeState(world);
    EXPECT_EQ(flags(), 7);
    const auto ref = std::find_if(snapshot.mReferences.begin(), snapshot.mReferences.end(),
        [&](const auto& r) { return r.mKey == marker.mFormKey; });
    ASSERT_NE(ref, snapshot.mReferences.end());
    ref->mCustomState[MWWorld::mapMarkerRevealKey] = std::int64_t(2);
    EXPECT_THROW(MWWorld::Game::prepareSaveState(world, snapshot), std::invalid_argument);
}

TEST(OblivionMapTravel, ShowMapRestoresAnUnvisitedLandmark)
{
    const std::array<float, 6> position{1200.f, 1800.f, 24.f, 0.f, 0.f, 0.f};
    const auto marker = record(ESM4::REC_REFR, 0xe41, sub(ESM::fourCC("NAME"), bytes(0xb00u))
        + sub(ESM::fourCC("XMRK"), {}) + sub(ESM::fourCC("DATA"), bytes(position)));
    const auto room = record(ESM4::REC_CELL, 0xe40, sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior})));
    SwitchFixture fixture(false, false, cellGroup(0, ESM4::REC_CELL, room)
        + cellGroup(6, 0xe40, cellGroup(9, 0xe40, marker)), 2);
    auto& world = fixture.mFixture.mWorld;
    auto* scripts = MWWorld::scriptHost(world);
    const auto* placed = world.getStore().search<ESM4::Reference>(key(0xe41));
    ASSERT_NE(placed, nullptr);
    ASSERT_TRUE(world.getWorldModel().getPtr(placed->mId).isEmpty());
    scripts->call("ShowMap", {}, {ObScript::ReferenceValue{key(0xe41), {}}}, {}, {});
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    TestingOpenMW::readNativeSnapshot(fixture.mFixture, saved);
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    EXPECT_EQ(MWWorld::oblivionMapMarkerFlags(*placed, scripts->revealedMapMarkers()), 1);
    EXPECT_TRUE(world.getWorldModel().getPtr(placed->mId).isEmpty());
    const auto resaved = MWWorld::Game::captureRuntimeState(world);
    const auto found = std::ranges::find(resaved.mReferences, key(0xe41), &ESM4::RuntimeReferenceState::mKey);
    ASSERT_NE(found, resaved.mReferences.end());
    EXPECT_EQ(found->mPosition.asVec3(), placed->mPos.asVec3());
}

TEST(OblivionTutorialDoor, RestoredAnimationOwnerReportsDoorTransitionAndEndpointWithoutReferenceRotation)
{
    AnimatedDoorFixture f;
    auto& saved = f.mDoor.getRefData().getAnimationState().mScriptedAnims;
    saved.emplace_back();
    auto& pose = saved.front();
    for (const auto group : {"open", "close"})
    {
        pose.mGroup = group;
        pose.mAbsolute = false;
        for (const float progress : {0.f, .5f, 1.f})
        {
            pose.mTime = progress;
            const bool open = pose.mGroup == "open";
            EXPECT_EQ(f.query(), open ? (progress == 1 ? 1 : 2) : (progress == 1 ? 3 : 4));
            EXPECT_FLOAT_EQ(f.mDoor.getRefData().getPosition().rot[2], 0.f);
        }
    }
}

TEST(OblivionTutorialDoor, HingeFallbackAndUnknownAbsolutePoseDoNotInventAnimatedState)
{
    AnimatedDoorFixture f;
    auto& world = f.mFixture.mWorld;
    EXPECT_FALSE(MWWorld::oblivionAnimatedDoorState(world, f.mDoor));
    EXPECT_EQ(f.query(), 3);
    auto position = f.mDoor.getRefData().getPosition();
    position.rot[2] = .5f;
    f.mDoor.getRefData().setPosition(position);
    EXPECT_EQ(f.query(), 1);
    f.mDoor.getClass().setDoorState(f.mDoor, MWWorld::DoorState::Opening);
    EXPECT_EQ(f.query(), 2);
    f.mDoor.getClass().setDoorState(f.mDoor, MWWorld::DoorState::Closing);
    EXPECT_EQ(f.query(), 4);
    f.mDoor.getClass().setDoorState(f.mDoor, MWWorld::DoorState::Idle);
    auto& saved = f.mDoor.getRefData().getAnimationState().mScriptedAnims;
    saved.emplace_back();
    saved.front().mGroup = "open";
    saved.front().mTime = 1;
    saved.front().mAbsolute = true;
    EXPECT_FALSE(MWWorld::oblivionAnimatedDoorState(world, f.mDoor));
    EXPECT_EQ(f.query(), 1); // The hinge still owns the rotated reference.
    saved.front().mAbsolute = false;
    f.mDoor.getClass().setDoorState(f.mDoor, MWWorld::DoorState::Closing);
    EXPECT_EQ(f.query(), 4); // A real hinge transition overrides an old saved pose.
    f.mDoor.getClass().setDoorState(f.mDoor, MWWorld::DoorState::Idle);
    saved.front().mGroup = "forward";
    EXPECT_FALSE(MWWorld::oblivionAnimatedDoorState(world, f.mDoor));
    EXPECT_FALSE(MWWorld::oblivionAnimatedDoorState(world, f.mSwitch));
}

TEST(OblivionDialogueMenu, FactionReactionCommandChangesOnlyTheDirectedWinningPairIncludingZero)
{
    for (const bool shifted : {false, true})
    {
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        const auto* npc = world.getStore().search<ESM4::Npc>(key(0x800));
        ESM4::Faction a{}, b{};
        a.mId = {0xd00,npc->mId.mContentFile}; a.mFormKey = key(0xd00); a.mEditorId = "FactionA";
        b.mId = {0xd01,npc->mId.mContentFile}; b.mFormKey = key(0xd01); b.mEditorId = "FactionB";
        a.mRelationships = {{b.mFormKey, -40}};
        b.mRelationships = {{a.mFormKey, 17}};
        world.getStore().getWritable<ESM4::Faction>().insertStatic(a,a.mFormKey);
        world.getStore().getWritable<ESM4::Faction>().insertStatic(b,b.mFormKey);
        auto* scripts = MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        std::vector<ObScript::Value> args{ObScript::ReferenceValue{a.mFormKey,{}},ObScript::ReferenceValue{b.mFormKey,{}},std::int64_t(30)};
        EXPECT_EQ(MWWorld::Game::getFactionReaction(world, a.mFormKey,b.mFormKey), -40);
        for (const auto value : {30, -100, 0})
        {
            args[2] = std::int64_t(value);
            scripts->call("SetFactionReaction", {}, args, context, {});
            EXPECT_EQ(MWWorld::Game::getFactionReaction(world, a.mFormKey,b.mFormKey), value);
            EXPECT_EQ(MWWorld::Game::getFactionReaction(world, b.mFormKey,a.mFormKey), 17);
            const std::vector<ObScript::Value> query{ObScript::ReferenceValue{a.mFormKey,{}},ObScript::ReferenceValue{b.mFormKey,{}}};
            EXPECT_EQ(ObScript::asInteger(scripts->call("GetFactionReaction", {}, query, context, {})), value);
        }
        const auto snapshot = MWWorld::Game::captureRuntimeState(world);
        EXPECT_EQ(snapshot.mFactionReactions.at({a.mFormKey,b.mFormKey}), 0);
        EXPECT_EQ(ESM4::RuntimeState::deserializeBinary(snapshot.serializeBinary()).mFactionReactions,
            snapshot.mFactionReactions);
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, snapshot));
        auto bad = snapshot;
        bad.mFactionReactions[{a.mFormKey,key(0x800)}] = 30;
        EXPECT_THROW(MWWorld::Game::prepareSaveState(world, bad), std::runtime_error);
        EXPECT_EQ(world.getStore().search<ESM4::Faction>(a.mFormKey)->mRelationships.front().mModifier,-40);
        EXPECT_FALSE(MWWorld::Game::setFactionReaction(world, a.mFormKey,key(0x800),30));
        EXPECT_FALSE(MWWorld::Game::getFactionReaction(world, a.mFormKey,key(0x800)));
    }
}

TEST(OblivionDialogueMenu, ProcessAlertCommandAndConditionShareSavedStateWithoutUsingAlarm)
{
    for (bool shifted : {false,true})
    {
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        auto& combat = *MWMechanics::combatService(world);
        auto* scripts = MWWorld::scriptHost(world);
        ObScript::RuntimeContext context; context.mSelf = f.mActor.getCellRef().getFormKey();
        auto& stats = f.mActor.getClass().getCreatureStats(f.mActor);
        stats.setAlarmed(true);
        const auto query = [&]() { return ObScript::asInteger(scripts->call("GetIsAlerted", {}, {}, context, {})); };
        EXPECT_EQ(query(),0);
        for (const auto raw : {1,2,255,0,-1,std::numeric_limits<std::int32_t>::min(),
                 std::numeric_limits<std::int32_t>::max()})
        {
            const std::vector<ObScript::Value> args{std::int64_t(raw)};
            scripts->call("SetAlert", {}, args, context, {});
            EXPECT_EQ(query(),raw>0);
            EXPECT_TRUE(stats.isAlarmed());
            ESM4::PackageCondition condition{};
            condition.mFunction = 91; condition.mOperator = ESM4::ConditionOperator::Equal;
            condition.mComparisonValue = raw>0;
            EXPECT_EQ(MWMechanics::packageService(world)->evaluateDialogueConditions(
                f.mActor,world.getPlayerPtr(),std::span(&condition,1)),ESM4::ConditionResult::True);
        }
        auto low = *combat.findActorValues(context.mSelf);
        low.mProcess = ESM4::ActorValueProcess::Low;
        low.mProcessAction.reset(); low.mProcessKnockedState.reset();
        combat.publishNonPlayerValues(f.mActor,low);
        EXPECT_TRUE(MWWorld::Game::setAlerted(world, context.mSelf,1));
        EXPECT_TRUE(MWWorld::Game::getAlerted(world, context.mSelf));
        const auto snapshot = MWWorld::Game::captureRuntimeState(world);
        const auto restored = ESM4::RuntimeState::deserializeBinary(snapshot.serializeBinary());
        const auto owner = std::find_if(restored.mNativeActorValues.begin(),restored.mNativeActorValues.end(),
            [&](const auto& row) { return row.mActor==context.mSelf; });
        ASSERT_NE(owner,restored.mNativeActorValues.end()); EXPECT_EQ(owner->mProcessAlerted,true);
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, restored));
        context.mSelf = key(0xdead);
        EXPECT_FALSE(MWWorld::Game::setAlerted(world, context.mSelf,1));
        const std::vector<ObScript::Value> noProcess{std::int64_t(1)};
        scripts->call("SetAlert", {}, noProcess, context, {});
        EXPECT_EQ(query(),0);
        EXPECT_EQ(combat.findActorValues(context.mSelf),nullptr);
    }
}

TEST(OblivionEnableParent, NativeBitZeroOverridesOwnFlagAndCyclesAreExplicit)
{
    const auto parent = key(0xc00), child = key(0xc01), grandchild = key(0xc02);
    for (bool parentEnabled : {false, true}) for (bool ownEnabled : {false, true})
    for (unsigned flags : {0u, 1u, 2u, 3u, 0xc6e000u, 0xc6e001u})
    {
        std::map<ESM::FormKey, MWWorld::OblivionEnableReference> nodes{
            {parent, {parentEnabled, {}, false}}, {child, {ownEnabled, parent, (flags & 1u) != 0}},
            {grandchild, {false, child, true}}};
        const auto lookup = [&](const auto& k) -> std::optional<MWWorld::OblivionEnableReference> {
            const auto found = nodes.find(k);
            return found == nodes.end() ? std::nullopt : std::optional(found->second);
        };
        const bool expected = parentEnabled != bool(flags & 1u);
        EXPECT_EQ(MWWorld::resolveOblivionEnableState(child, lookup), expected);
        EXPECT_EQ(MWWorld::resolveOblivionEnableState(grandchild, lookup), !expected);
        nodes.erase(parent);
        EXPECT_EQ(MWWorld::resolveOblivionEnableState(child, lookup), ownEnabled);
        nodes[parent] = {parentEnabled, grandchild, false};
        EXPECT_THROW(MWWorld::resolveOblivionEnableState(child, lookup), std::runtime_error);
    }
}

TEST(OblivionEnableParent, GetParentRefReturnsImmediateEnableParentRatherThanOwningCell)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted, true);
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        const auto query = [&](unsigned reference) {
            ObScript::RuntimeContext context;
            context.mSelf = key(reference);
            return std::get<ObScript::ReferenceValue>(scripts.call("GetParentRef", {}, {}, context, {})).mKey;
        };
        EXPECT_EQ(query(0xb02), key(0xa00));
        EXPECT_EQ(query(0xb06), key(0xa00)); // Inversion does not change parent identity.
        EXPECT_EQ(query(0xb07), key(0xb06)); // Return the immediate parent, not the root.
        EXPECT_TRUE(query(0xa00).isNull()); // Owning CELL is not an enable parent.
        EXPECT_TRUE(query(0xdead).isNull());

        ObScript::RuntimeContext context;
        context.mSelf = key(0xb02);
        const auto parent = scripts.call("GetParentRef", {}, {}, context, {});
        EXPECT_NO_THROW(scripts.call("EvaluatePackage", parent, {}, context, {}));
    }
}

TEST(OblivionEnableParent, LoadedLinksScriptQueriesAndSavedFlagsFollowRootChanges)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted, true);
        auto& world = f.mFixture.mWorld;
        auto& cell = *f.mActor.getCell();
        const auto resident = [&](unsigned id) {
            MWWorld::Ptr result;
            cell.forEach([&](const MWWorld::Ptr& ptr) {
                if (ptr.getCellRef().getFormKey() == key(id)) result = ptr;
                return true;
            }, true);
            return result;
        };
        const auto inverse = resident(0xb06), grandchild = resident(0xb07);
        ASSERT_FALSE(inverse.isEmpty()); ASSERT_FALSE(grandchild.isEmpty());
        EXPECT_FALSE(f.mSwitch.getRefData().isEnabled());
        EXPECT_EQ(MWWorld::Game::getReferenceEnabled(world, key(0xb02)), true);
        MWWorld::Game::synchronizeEnableParents(world, &cell);
        const auto check = [&](bool rootEnabled) {
            EXPECT_EQ(f.mActor.getRefData().isEnabled(), rootEnabled);
            EXPECT_EQ(f.mSwitch.getRefData().isEnabled(), rootEnabled);
            EXPECT_EQ(inverse.getRefData().isEnabled(), !rootEnabled);
            EXPECT_EQ(grandchild.getRefData().isEnabled(), rootEnabled);
            const auto saved = MWWorld::Game::captureRuntimeState(world);
            for (const auto& ptr : {f.mSwitch, inverse, grandchild})
            {
                const auto k = ptr.getCellRef().getFormKey();
                ObScript::RuntimeContext context; context.mSelf = k;
                EXPECT_EQ(ObScript::asInteger(MWWorld::scriptHost(world)->call(
                    "GetDisabled", {}, {}, context, {})), !ptr.getRefData().isEnabled());
                const auto found = std::find_if(saved.mReferences.begin(), saved.mReferences.end(),
                    [&](const auto& row) { return row.mKey == k; });
                ASSERT_NE(found, saved.mReferences.end());
                EXPECT_EQ(found->mEnabled, ptr.getRefData().isEnabled());
            }
            EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, saved));
        };
        check(true);
        ObScript::RuntimeContext root; root.mSelf = f.mActor.getCellRef().getFormKey();
        MWWorld::scriptHost(world)->call("Disable", {}, {}, root, {});
        check(false);
        // Original GameMode scripts repeat the same command on every frame.
        // No-op writes must retain root/child/inverted-child saved flags.
        for (int repeat = 0; repeat < 3; ++repeat)
            MWWorld::scriptHost(world)->call("Disable", {}, {}, root, {});
        check(false);
        auto& ai = *MWMechanics::packageService(world);
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        ASSERT_NE(ai.state(root.mSelf), nullptr);
        const auto before = *ai.state(root.mSelf);
        ai.updateUnloaded(1.f);
        const auto after = *ai.state(root.mSelf);
        EXPECT_EQ(after.mNextLowProcessTick, before.mNextLowProcessTick);
        EXPECT_EQ(after.mSelectionGeneration, before.mSelectionGeneration);
        EXPECT_EQ(after.mActionTimer, before.mActionTimer);
        MWWorld::scriptHost(world)->call("Enable", {}, {}, root, {});
        check(true);
        for (int repeat = 0; repeat < 3; ++repeat)
            MWWorld::scriptHost(world)->call("Enable", {}, {}, root, {});
        check(true);
    }
}

TEST(OblivionEnableParent, InactiveArrivalResolvesParentBeforeTestingVisibility)
{
    SwitchFixture f(false, true);
    auto& world = f.mFixture.mWorld;
    MWWorld::Ptr child, inverse;
    f.mActor.getCell()->forEach([&](const MWWorld::Ptr& ptr) {
        const auto id = ptr.getCellRef().getFormKey();
        if (id == key(0xb08)) child = ptr;
        if (id == key(0xb06)) inverse = ptr;
        return true;
    }, true);
    ASSERT_FALSE(child.isEmpty());
    ASSERT_FALSE(inverse.isEmpty());
    world.getWorldModel().registerPtr(f.mActor);
    // A cell loaded for an AI arrival still carries its initial flags.
    f.mActor.getRefData().disable();
    child.getRefData().enable();
    inverse.getRefData().disable();
    EXPECT_FALSE(MWWorld::prepareOblivionActorVisibility(world, child));
    EXPECT_FALSE(child.getRefData().isEnabled());
    EXPECT_TRUE(MWWorld::prepareOblivionActorVisibility(world, inverse));
    EXPECT_TRUE(inverse.getRefData().isEnabled());
    EXPECT_FALSE(MWWorld::prepareOblivionActorVisibility(world, f.mActor));

    f.mActor.getRefData().enable();
    EXPECT_TRUE(MWWorld::prepareOblivionActorVisibility(world, child));
    EXPECT_FALSE(MWWorld::prepareOblivionActorVisibility(world, inverse));
}

TEST(OblivionEnableParent, DirectDisableKeepsAnEnabledChildAndItsActorState)
{
    SwitchFixture f(false, true);
    auto& world = f.mFixture.mWorld;
    auto& cell = *f.mActor.getCell();
    const auto child = key(0xb08);
    MWWorld::Ptr childPtr;
    cell.forEach([&](const MWWorld::Ptr& ptr) {
        if (ptr.getCellRef().getFormKey() != child)
            return true;
        childPtr = ptr;
        return false;
    }, true);
    ASSERT_FALSE(childPtr.isEmpty());
    world.getWorldModel().registerPtr(childPtr);
    MWWorld::Game::synchronizeEnableParents(world, &cell);
    ASSERT_TRUE(childPtr.getRefData().isEnabled());
    auto& scripts = *MWWorld::scriptHost(world);
    ObScript::RuntimeContext context;
    context.mSelf = child;
    scripts.call("SetActorAlpha", {}, {0.5}, context, {});
    ASSERT_EQ(scripts.scriptedActorAlpha(child), 0.5f);

    scripts.call("Disable", {}, {}, context, {});

    EXPECT_TRUE(childPtr.getRefData().isEnabled());
    EXPECT_EQ(scripts.scriptedActorAlpha(child), 0.5f);
}

namespace
{
    std::string sameCellTeleportRecords(bool reachableExit, bool foreignCell = false, bool lockedOwner = false,
        const std::string& sourceExtra = {}, unsigned sourceLockKey = 0, float unreachableLanding = 0.f)
    {
        const auto group = [](unsigned kind, const std::string& data, unsigned label = 0xb04) {
            return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
                + bytes(label) + bytes(kind) + bytes(0u) + data;
        };
        const auto placed = [&](unsigned id, unsigned base, float x, float z,
                                unsigned target = 0, float landing = 0.f) {
            const std::array<float, 6> position{x,0,z,0,0,0};
            const std::array<float, 6> arrival{landing,0,0,0,0,0};
            auto data = sub(ESM::fourCC("NAME"), bytes(base))
                + sub(ESM::fourCC("DATA"), bytes(position));
            if (target) data += sub(ESM::fourCC("XTEL"), bytes(target) + bytes(arrival));
            if ((lockedOwner || sourceLockKey) && id == 0xd01)
            {
                data += sub(ESM::fourCC("XLOC"), bytes(64u) + bytes(sourceLockKey) + bytes(0u));
                if (lockedOwner)
                    data += sub(ESM::fourCC("XOWN"), bytes(0x800u));
            }
            return record(ESM4::REC_REFR, id, data);
        };
        // Two disconnected components. Door model origins are above the
        // floor; XTEL landing positions and PGRD approaches are on the floor.
        std::string points;
        for (float x : (foreignCell ? std::vector<float>{0.f,128.f} : std::vector<float>{0.f,128.f,1024.f,1280.f}))
            points += bytes(x) + bytes(0.f) + bytes(0.f) + std::string{char(1),char(0),char(0),char(0)};
        const std::array<std::int16_t, 4> links{1,0,3,2};
        const auto pathgrid = record(ESM4::REC_PGRD, 0xd04,
            sub(ESM::fourCC("DATA"), bytes(std::int16_t{static_cast<std::int16_t>(foreignCell ? 2 : 4)}))
            + sub(ESM::fourCC("PGRP"), points) + sub(ESM::fourCC("PGRR"), bytes(links).substr(0,foreignCell ? 4 : 8)));
        const auto package = record(ESM4::REC_PACK, 0xd05,
            sub(ESM::fourCC("PKDT"), bytes(4u) + std::string{char(6),char(0),char(0),char(0)})
            + sub(ESM::fourCC("PSDT"), std::string{char(0xff),char(0xff),char(0),char(0xff)} + bytes(0u))
            + sub(ESM::fourCC("PLDT"), bytes(0u) + bytes(0xd03u) + bytes(0u)));
        std::string foreign;
        const auto destination = placed(0xd02,0xd00,1024,160,0xd01,128)
            + placed(0xd03,0xb00,1280,0);
        if (foreignCell)
        {
            std::string destinationPoints;
            for (float x : {1024.f,1280.f})
                destinationPoints += bytes(x) + bytes(0.f) + bytes(0.f) + std::string{char(1),char(0),char(0),char(0)};
            foreign = group(0,record(ESM4::REC_CELL,0xd06,
                sub(ESM::fourCC("EDID"),std::string("TeleportDestination\0",20))
                + sub(ESM::fourCC("FULL"),std::string("Destination Hall\0",17))
                + sub(ESM::fourCC("DATA"),bytes(std::uint16_t{ESM4::CELL_Interior}))),ESM4::REC_CELL)
                + group(6,group(9,destination + record(ESM4::REC_PGRD,0xd07,
                    sub(ESM::fourCC("DATA"),bytes(std::int16_t{2}))
                    + sub(ESM::fourCC("PGRP"),destinationPoints)
                    + sub(ESM::fourCC("PGRR"),bytes(links).substr(0,4))),0xd06),0xd06);
        }
        return record(ESM4::REC_DOOR, 0xd00, sub(ESM::fourCC("EDID"), std::string("TestTeleportDoor\0",17)))
            + group(6, group(9, placed(0xd01,0xd00,128,160,0xd02,reachableExit ? 1024.f : unreachableLanding)
                + sourceExtra + (foreignCell ? std::string{} : destination) + pathgrid)) + foreign + package;
    }
}

TEST(OblivionConsole, SelectsPlacedReferencesByHexInPluginOrderEvenAfterScriptFiles)
{
    for (const bool shifted : { false, true })
    {
        MenuFixture fixture(ESM4::INFO_SayOnce, shifted);
        const auto select = [](const char* text) {
            std::istringstream arguments(text);
            return Oblivion::consoleRules().mResolve(arguments);
        };
        const auto player = fixture.mFixture.mWorld.getPlayerPtr();
        EXPECT_EQ(select("14"), player);
        EXPECT_EQ(select("Player"), player);
        EXPECT_EQ(select("00000014"), player);
        EXPECT_EQ(select("a00"), fixture.mActor);
        EXPECT_EQ(select("0X00000A00"), fixture.mActor);
        EXPECT_EQ(select("\"00000a00\""), fixture.mActor);
        EXPECT_EQ(select("content:headless.esm:000a00"), fixture.mActor);
        for (const auto* bad : { "", "0", "14 extra", "800", "100000a00", "01000a00", "A00z", "-1", "ff000000" })
            EXPECT_THROW(select(bad), std::exception) << bad;
    }
}

TEST(OblivionConsole, AssignmentsReachTheQuestRuntimeAndTheNextConsoleExpression)
{
    const auto global = record(ESM4::REC_GLOB, 0xc30,
        sub(ESM::fourCC("EDID"), std::string("PCVampire\0", 10))
        + sub(ESM::fourCC("FNAM"), "s") + sub(ESM::fourCC("FLTV"), bytes(0.f)));
    MenuFixture fixture(ESM4::INFO_SayOnce, true, {}, false, global);
    auto& world = fixture.mFixture.mWorld;
    auto* host = MWWorld::scriptHost(world);
    ASSERT_NE(host, nullptr);
    const auto assign = Oblivion::consoleRules().mSetGlobal;
    ASSERT_NE(assign, nullptr);
    EXPECT_FALSE(assign("Gold001", 2));
    EXPECT_FALSE(assign("UnknownVariable", 2));
    ASSERT_TRUE(assign("pcvampire", 1));
    EXPECT_EQ(ObScript::asInteger(host->resolveName("PCVampire", {})), 1);
    ASSERT_TRUE(assign("PCVAMPIRE", world.getGlobalInt(std::string_view("pcvampire")) + 1));
    EXPECT_EQ(ObScript::asInteger(host->resolveName("pcvampire", {})), 2);
    EXPECT_EQ(world.getGlobalInt(std::string_view("PCVampire")), 2);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_NE(run, nullptr);
    EXPECT_EQ(run("sHoW pcvampire", fixture.mActor), "Value = 2.0000");
    EXPECT_FALSE(run("show Gold001", {}));
    EXPECT_FALSE(run("show PCVampire + 1", {}));
    EXPECT_FALSE(run("show", {}));
}

TEST(OblivionConsole, FractionalGlobalsRejectNonfiniteWritesWithoutChangingTheScriptValue)
{
    const auto global = record(ESM4::REC_GLOB, 0xc30,
        sub(ESM::fourCC("EDID"), std::string("FloatCounter\0", 13))
        + sub(ESM::fourCC("FNAM"), "f") + sub(ESM::fourCC("FLTV"), bytes(0.f)));
    MenuFixture fixture(ESM4::INFO_SayOnce, false, {}, false, global);
    auto& world = fixture.mFixture.mWorld;
    auto* host = MWWorld::scriptHost(world);
    ASSERT_NE(host, nullptr);
    const auto assign = Oblivion::consoleRules().mSetGlobal;
    ASSERT_NE(assign, nullptr);
    ASSERT_TRUE(assign("FloatCounter", 3.25f));
    EXPECT_THROW(assign("FloatCounter", std::numeric_limits<float>::infinity()), std::runtime_error);
    EXPECT_EQ(ObScript::asNumber(host->resolveName("FloatCounter", {})), 3.25);
    EXPECT_EQ(world.getGlobalFloat(std::string_view("FloatCounter")), 3.25f);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_NE(run, nullptr);
    EXPECT_EQ(run("Show FloatCounter", {}), "Value = 3.2500");
}

TEST(OblivionConsole, QueriesUseTheSelectedActorOrExplicitSubjectAndNativeQuestState)
{
    MenuFixture fixture(ESM4::INFO_SayOnce, true);
    auto& world = fixture.mFixture.mWorld;
    auto* host = MWWorld::scriptHost(world);
    ASSERT_NE(host, nullptr);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_NE(run, nullptr);
    auto position = fixture.mActor.getRefData().getPosition();
    position.pos[2] = -102.75f;
    fixture.mActor.getRefData().setPosition(position);
    EXPECT_EQ(run("gEtPoS z", fixture.mActor), "GetPos >> -102.75");
    EXPECT_EQ(run("a00.getpos Z", {}), "GetPos >> -102.75");
    EXPECT_EQ(run("player.getitemcount f", fixture.mActor), "GetItemCount >> 0.00");
    EXPECT_EQ(run("14.getitemcount Gold001", {}), "GetItemCount >> 0.00");
    const auto expected = host->call("getav", ObScript::ReferenceValue{ESM::FormKey::dynamic("player", 1), {}},
        {std::string("health")}, {}, {});
    EXPECT_EQ(run("player.getav Health", fixture.mActor),
        std::format("GetActorValue: Health >> {:.2f}", ObScript::asNumber(expected)));
    host->setStage(key(0x900), 20);
    EXPECT_EQ(run("GetStage MenuQuest", fixture.mActor), "GetStage >> 20.00");
    EXPECT_EQ(run("900.GetStageDone 20", {}), "GetStageDone >> 1.00");
    EXPECT_EQ(run("getstagedone 900 32", {}), "GetStageDone >> 0.00");
    EXPECT_FALSE(run("togglenavmesh", {}));
    for (const auto* invalid : { "GetPos", "getpos q", "GetAV health", "player.GetAV BadName",
             "player.GetItemCount 12345678", "getstage 800", "getstagedone 900 20x", "getstage 900 extra" })
        EXPECT_THROW(run(invalid, {}), std::exception) << invalid;
    EXPECT_EQ(fixture.stage(), 20);
}

TEST(OblivionConsole, AcceptsFractionalAnglesAndChecksAllCoordinatesBeforeMoving)
{
    MenuFixture fixture(ESM4::INFO_SayOnce, true);
    const auto run = Oblivion::consoleRules().mExecute;
    EXPECT_EQ(run("SetAngle z -14.75", fixture.mActor), "");
    EXPECT_EQ(run("a00.getangle Z", {}), "GetAngle >> -14.75");
    EXPECT_EQ(run("a00.setangle Z 8.5", {}), "");
    const auto before = fixture.mActor.getRefData().getPosition().asVec3();
    for (const auto* invalid : { "setangle z NaN", "setangle x -inf", "setangle w 5", "setangle z 1 2",
             "setpos x 1e50", "setpos z 1.25f", "moveto 800", "moveto", "moveto a00 1 2 3 4",
             "MoveToMarker a00 1 2 --3", "moveto a00 0 nan" })
        EXPECT_THROW(run(invalid, fixture.mActor), std::runtime_error) << invalid;
    EXPECT_EQ(run("getangle z", fixture.mActor), "GetAngle >> 8.50");
    EXPECT_EQ(fixture.mActor.getRefData().getPosition().asVec3(), before);
}

TEST(OblivionDialogueMenu, MovedQuestTargetReloadsFromAnUnregisteredHoldingCell)
{
    MenuFixture f(ESM4::INFO_SayOnce, true);
    auto& world = f.mFixture.mWorld;
    auto& model = world.getWorldModel();
    const auto* base = f.mActor.get<ESM4::Npc>()->mBase;
    auto placed = *world.getStore().search<ESM4::ActorCharacter>(key(0xa00));
    placed.mId.mIndex = 0xa02;
    placed.mFormKey = key(0xa02);
    MWWorld::LiveCellRef<ESM4::Npc> live(placed, base);
    auto& source = model.getCell(placed.mParent);
    auto* target = source.insert(&live);
    ASSERT_TRUE(model.getPtr(placed.mId).isEmpty());
    auto* destination = f.mActor.getCell();
    ASSERT_NE(destination, &source);

    // The cell record contains a movement tag without a TES3 object
    // record. Another actor with the same base is already registered.
    auto stream = std::make_unique<std::stringstream>();
    ESM::ESMWriter writer;
    writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
    writer.save(*stream);
    writer.startRecord(ESM::REC_CSTA);
    writer.writeFormId(ESM::FormId{placed.mId.mIndex, 0}, true, "MVRF");
    writer.writeCellId(destination->getCell()->getId());
    writer.endRecord(ESM::REC_CSTA);
    ESM::ESMReader reader;
    reader.open(std::move(stream), "quest-target");
    const std::map<int, int> mapping{{0, placed.mId.mContentFile}, {placed.mId.mContentFile, placed.mId.mContentFile}};
    reader.setContentFileMapping(&mapping);
    reader.getRecName();
    reader.getRecHeader();
    struct Callback final : MWWorld::CellStore::GetCellStoreCallback
    {
        MWWorld::CellStore* mDestination;
        MWWorld::CellStore* getCellStore(const ESM::RefId& id) override
        {
            return id == mDestination->getCell()->getId() ? mDestination : nullptr;
        }
    } callback;
    callback.mDestination = destination;
    source.readReferences(reader, &callback);
    const auto moved = model.getPtr(placed.mId);
    ASSERT_FALSE(moved.isEmpty());
    EXPECT_EQ(moved.getBase(), target);
    EXPECT_EQ(moved.getCell(), destination);
    EXPECT_EQ(destination->getOriginCell(moved), &source);
    EXPECT_EQ(model.getPtr(f.mActor.getCellRef().getRefNum()), f.mActor);
}

TEST(OblivionDialogueMenu, RejectsBadPositionWorldDestinationsBeforeMovingTheObjective)
{
    MenuFixture fixture(ESM4::INFO_SayOnce, true);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    ESM4::World plane{};
    plane.mId = {0xe00, fixture.mActor.getCellRef().getRefNum().mContentFile};
    world.getStore().getWritable<ESM4::World>().insertStatic(plane, key(0xe00));
    const ObScript::Value destination = ObScript::ReferenceValue{key(0xe00), {}};
    const ObScript::Value wrongType = ObScript::ReferenceValue{key(0x800), {}};
    ObScript::RuntimeContext context;
    context.mSelf = key(0xa00);
    const auto old = fixture.mActor.getRefData().getPosition();
    const auto* cell = fixture.mActor.getCell();
    for (const auto* command : {"PosWorld", "PositionWorld"})
    {
        EXPECT_THROW(scripts.call(command, {}, {1., 2., 3., 4., wrongType}, context, {}), ObScript::RuntimeError);
        EXPECT_THROW(scripts.call(command, {}, {1., 2., 3., 4.}, context, {}), ObScript::RuntimeError);
        EXPECT_THROW(scripts.call(command, {}, {1., 2., 3., 4., destination, 5.}, context, {}), ObScript::RuntimeError);
        EXPECT_THROW(scripts.call(command, {}, {1e50, 2., 3., 4., destination}, context, {}), ObScript::RuntimeError);
        EXPECT_THROW(scripts.call(command, {}, {1., 2., 3., std::numeric_limits<double>::quiet_NaN(), destination},
            context, {}), ObScript::RuntimeError);
        EXPECT_EQ(fixture.mActor.getRefData().getPosition().asVec3(), old.asVec3());
        EXPECT_EQ(fixture.mActor.getRefData().getPosition().rot[2], old.rot[2]);
        EXPECT_EQ(fixture.mActor.getCell(), cell);
    }
}

TEST(OblivionConsole, OpensCharacterAndAltarMenusThroughTheGameScriptCommands)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::vector<MWGui::GuiMode> mStack;
        MWGui::GuiMode getMode() const override { return mStack.empty() ? MWGui::GM_None : mStack.back(); }
        void removeGuiMode(MWGui::GuiMode mode) override { std::erase(mStack, mode); }
        void pushGuiMode(MWGui::GuiMode mode) override { mStack.push_back(mode); }
    } windows;
    MenuFixture fixture;
    fixture.mFixture.mEnvironment.setWindowManager(windows);
    const auto run = Oblivion::consoleRules().mExecute;
    EXPECT_THROW(run("ShowRaceMenu 1", {}), std::exception);
    EXPECT_THROW(run("a00.ShowEnchantment", {}), std::exception);
    EXPECT_TRUE(windows.mStack.empty());
    EXPECT_EQ(run("ShowRaceMenu", fixture.mActor), "");
    EXPECT_EQ(windows.getMode(), MWGui::GM_Race);
    EXPECT_EQ(run("showbirthsignmenu", {}), "");
    EXPECT_EQ(windows.getMode(), MWGui::GM_Birth);
    EXPECT_EQ(run("showClassMenu", {}), "");
    EXPECT_EQ(windows.mStack, (std::vector<MWGui::GuiMode>{ MWGui::GM_ClassPick }));
    windows.mStack.clear();
    EXPECT_EQ(run("showspellmaking", {}), "");
    EXPECT_EQ(run("ShowSpellMaking", {}), "");
    EXPECT_EQ(windows.mStack, (std::vector<MWGui::GuiMode>{ MWGui::GM_SpellCreation }));
    windows.mStack.clear();
    EXPECT_EQ(run("showenchantment", {}), "");
    EXPECT_EQ(windows.getMode(), MWGui::GM_Enchanting);
}

TEST(OblivionConsole, AppliesWholeValidatedCommandsAndKeepsScriptModifiersSeparate)
{
    MenuFixture fixture(ESM4::INFO_SayOnce, true);
    auto& world = fixture.mFixture.mWorld;
    auto& combat = *MWMechanics::combatService(world);
    const auto actor = fixture.mActor.getCellRef().getFormKey();
    const auto run = Oblivion::consoleRules().mExecute;
    EXPECT_EQ(run("setav aggression 10", fixture.mActor), "");
    ObScript::RuntimeContext context;
    context.mSelf = actor;
    MWWorld::scriptHost(world)->call("ModAV", {}, { std::string("Aggression"), std::int64_t{ 7 } }, context, {});
    EXPECT_EQ(run("a00.ModActorValue Aggression -2", {}), "");
    EXPECT_EQ(run("getav aggression", fixture.mActor), "GetActorValue: Aggression >> 15.00");
    const auto& modifiers = combat.findActorValues(actor)->mValues.at(33).mModifiers;
    EXPECT_EQ(modifiers.at(1), 7);
    EXPECT_EQ(modifiers.at(2), -2);
    EXPECT_EQ(run("forceav aggression 8", fixture.mActor), "");
    EXPECT_EQ(run("GetActorValue Aggression", fixture.mActor), "GetActorValue: Aggression >> 8.00");
    for (const auto* invalid : { "setav aggression", "modav aggression 2 extra", "forceav aggression 2147483648",
             "a00.setav xxx 10", "setstage MenuQuest 20x", "setstage a00 10" })
        EXPECT_THROW(run(invalid, fixture.mActor), std::exception) << invalid;
    EXPECT_EQ(run("a00.getav aggression", {}), "GetActorValue: Aggression >> 8.00");
    EXPECT_EQ(run("setstage MenuQuest 20", fixture.mActor), "");
    EXPECT_EQ(fixture.stage(), 20);
    EXPECT_EQ(run("stopquest MenuQuest", {}), "");
    EXPECT_EQ(run("getquestrunning 900", {}), "GetQuestRunning >> 0.00");
    EXPECT_EQ(run("900.startquest", {}), "");
    EXPECT_EQ(run("getquestrunning menuquest", {}), "GetQuestRunning >> 1.00");
}

TEST(OblivionConsole, FactionChangesValidateTheTargetAndShareThePlayerScriptState)
{
    MenuFixture f(0, true, {}, false, record(ESM4::REC_FACT, 0xd00,
        sub(ESM::fourCC("EDID"), std::string("MenuGuild") + '\0') + sub(ESM::fourCC("DATA"), std::string(1, '\0'))));
    const auto run = Oblivion::consoleRules().mExecute;
    EXPECT_EQ(run("getpcinfaction d00", f.mActor), "GetPCInFaction >> 0.00");
    EXPECT_EQ(run("setfactionrank MenuGuild 4", f.mActor), "");
    EXPECT_EQ(run("a00.getfactionrank d00", {}), "GetFactionRank >> 4.00");
    EXPECT_EQ(run("player.setfactionrank d00 0", {}), "");
    EXPECT_EQ(run("getpcinfaction MenuGuild", {}), "GetPCInFaction >> 1.00");
    for (const std::string flag : { "PCExpelled", "PCFactionSteal", "PCFactionMurder", "PCFactionAttack" })
    {
        EXPECT_EQ(run("Set" + flag + " d00 1", f.mActor), "");
        EXPECT_EQ(run("Get" + flag + " MenuGuild", {}), "Get" + flag + " >> 1.00");
        EXPECT_EQ(run("Set" + flag + " d00 0", {}), "");
        EXPECT_EQ(run("Get" + flag + " d00", f.mActor), "Get" + flag + " >> 0.00");
    }
    for (const auto* invalid : { "player.setfactionrank 900 3", "getinfaction a00", "setpcexpelled 900 1",
             "player.setfactionrank d00 3 extra", "player.setpcfactionsteal d00 1", "getpcinfaction" })
        EXPECT_THROW(run(invalid, f.mActor), std::exception) << invalid;
    EXPECT_EQ(run("player.getfactionrank d00", {}), "GetFactionRank >> 0.00");
    EXPECT_EQ(run("player.setfactionrank d00 -1", {}), "");
    EXPECT_EQ(run("getpcinfaction d00", {}), "GetPCInFaction >> 0.00");
    // MenuFixture uses the player base for both references.
    EXPECT_EQ(run("getfactionrank d00", f.mActor), "GetFactionRank >> -1.00");
}

TEST(OblivionConsole, FencedGoldUsesTheGlobalScriptCounterEvenWithASelectedReference)
{
    MenuFixture f(0, true);
    const auto run = Oblivion::consoleRules().mExecute;
    EXPECT_EQ(run("getamountsoldstolen", f.mActor), "GetAmountSoldStolen >> 0.00");
    EXPECT_EQ(run("modamountsoldstolen 29", f.mActor), "");
    EXPECT_EQ(run("modamountsoldstolen -4", {}), "");
    EXPECT_THROW(run("a00.ModAmountSoldStolen 3", {}), std::exception);
    EXPECT_THROW(run("ModAmountSoldStolen 5 extra", {}), std::exception);
    EXPECT_EQ(run("GetAmountSoldStolen", {}), "GetAmountSoldStolen >> 25.00");
    auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
    EXPECT_EQ(ObScript::asInteger(scripts.call("GetAmountSoldStolen", {}, {}, {}, {})), 25);
}

TEST(OblivionConsole, QuestObjectCommandUsesTheBaseFormAndPersistsBothFlagStates)
{
    for (const bool shifted : { false, true })
    {
        MenuFixture fixture(0, shifted);
        auto& world = fixture.mFixture.mWorld;
        const auto run = Oblivion::consoleRules().mExecute;
        for (const auto* invalid : { "player.setquestobject f 1", "SetQuestObject 900 1", "setquestobject a00 1",
                 "setquestobject f", "setquestobject f 1x", "setquestobject f 1 extra" })
            EXPECT_THROW(run(invalid, fixture.mActor), std::exception) << invalid;
        EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mQuestBookFlags.empty());
        EXPECT_EQ(run("SetQuestObject Gold001 1", fixture.mActor), "");
        EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mQuestBookFlags.at(key(0xf)));
        EXPECT_EQ(run("setquestobject 0000000F 0", {}), "");
        EXPECT_EQ(run("setquestobject 800 1", {}), "");
        const auto state = MWWorld::Game::captureRuntimeState(world);
        EXPECT_FALSE(state.mQuestBookFlags.at(key(0xf)));
        EXPECT_TRUE(state.mQuestBookFlags.at(key(0x800)));
    }
}

TEST(OblivionConsole, QuestArrowsCheckTheLiveFlagWithoutDisplacingSelectedAmmunition)
{
    MenuFixture fixture(0, true);
    MWClass::Weapon::registerSelf();
    auto& world = fixture.mFixture.mWorld;
    auto& store = world.getStore();
    const auto install = [&](unsigned id, bool quest) {
        ESM4::Ammunition ammo{};
        ammo.mId = { id, fixture.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile };
        if (quest)
            ammo.mFlags |= ESM4::Rec_Persistent;
        store.getWritable<ESM4::Ammunition>().insertStatic(ammo, key(id));
        ESM::Weapon weapon;
        weapon.blank();
        weapon.mId = ESM::RefId(ammo.mId);
        weapon.mData.mType = ESM::Weapon::Arrow;
        store.insertStatic(weapon);
        return weapon.mId;
    };
    const auto ordinary = install(0x941, false);
    const auto guarded = install(0x942, true);
    const auto run = Oblivion::consoleRules().mExecute;
    ASSERT_EQ(run("player.additem 941 2", {}), "");
    ASSERT_EQ(run("player.additem 942 1", {}), "");
    ASSERT_EQ(run("player.equipitem 941", {}), "");
    EXPECT_TRUE(MWWorld::oblivionAmmoEquipWarning(world, ordinary).empty());
    EXPECT_EQ(MWWorld::oblivionAmmoEquipWarning(world, guarded), "#{sCanNotEquipQuestArrows}");
    EXPECT_EQ(run("player.equipitem 942", {}), "");
    EXPECT_EQ(run("player.getequipped 941", {}), "GetEquipped >> 1.00");
    EXPECT_EQ(run("player.getequipped 942", {}), "GetEquipped >> 0.00");
    ASSERT_EQ(run("setquestobject 942 0", {}), "");
    EXPECT_TRUE(MWWorld::oblivionAmmoEquipWarning(world, guarded).empty());
    ASSERT_EQ(run("player.equipitem 942", {}), "");
    EXPECT_EQ(run("player.getequipped 941", {}), "GetEquipped >> 0.00");
    EXPECT_EQ(run("player.getequipped 942", {}), "GetEquipped >> 1.00");
    ASSERT_EQ(run("setquestobject 942 1", {}), "");
    EXPECT_EQ(run("player.getequipped 942", {}), "GetEquipped >> 1.00");
    EXPECT_EQ(run("player.unequipitem 942", {}), "");
    EXPECT_EQ(run("player.getequipped 942", {}), "GetEquipped >> 0.00");
    EXPECT_EQ(run("player.getitemcount 942", {}), "GetItemCount >> 1.00");
}

TEST(OblivionConsole, InventoryAndSpellCommandsCheckTheRecordAndCountBeforeDispatch)
{
    for (const bool shifted : { false, true })
    {
        MenuFixture fixture(0, shifted);
        auto& world = fixture.mFixture.mWorld;
        auto& store = world.getStore();
        const auto run = Oblivion::consoleRules().mExecute;
        for (const auto* invalid : { "player.additem f -2", "player.additem f 0", "player.additem 900 1",
                 "player.additem f 2 extra", "player.additem f 1x", "player.removeitem f", "player.equipitem 800",
                 "player.addspell f", "player.removespell 900", "additem f 1" })
            EXPECT_THROW(run(invalid, {}), std::exception) << invalid;
        EXPECT_EQ(run("player.getitemcount f", fixture.mActor), "GetItemCount >> 0.00");
        EXPECT_EQ(run("player.additem 0000000F 12", fixture.mActor), "");
        EXPECT_EQ(run("player.getitemcount Gold001", {}), "GetItemCount >> 12.00");
        EXPECT_EQ(run("14.removeitem Gold001 3", {}), "");
        EXPECT_EQ(run("player.getitemcount f", {}), "GetItemCount >> 9.00");
        ESM4::Spell spell{};
        spell.mId = { 0xe57, fixture.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile };
        spell.mData.emplace();
        spell.mData->mType = ESM4::SpellData::Spell;
        spell.mEffects.emplace_back();
        store.getWritable<ESM4::Spell>().insertStatic(spell, key(0xe57));
        EXPECT_EQ(run("player.AddSpell e57", fixture.mActor), "");
        EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mPlayerSpellOverrides.at(key(0xe57)));
        EXPECT_EQ(run("player.removespell e57", fixture.mActor), "");
        EXPECT_FALSE(MWWorld::Game::captureRuntimeState(world).mPlayerSpellOverrides.at(key(0xe57)));
    }
}

TEST(OblivionQuestGuidance, PlayerMenuJournalRetainsSelectedQuestAndFirstNoteDatesWithoutOpeningTheMap)
{
    const auto quest = ESM::FormKey::content("Oblivion.esm", 0x28c05);
    const ESM::TrackedQuest::Entry entry{ quest, 150, 0 };
    const ESM::TrackedQuest::Date first{ 27, 7, 433 };
    Oblivion::Ui::QuestJournal journal;
    journal.recordDate(entry, { 0, 7, 433 });
    EXPECT_EQ(journal.countSavedGameRecords(), 0u);
    journal.recordDate(entry, first);
    EXPECT_EQ(journal.countSavedGameRecords(), 1u);
    journal.trackQuest(quest);
    journal.recordDate(entry, { 28, 7, 433 });

    const auto save = [](const MWGui::GameJournal& state) {
        auto stream = std::make_unique<std::stringstream>();
        ESM::ESMWriter writer;
        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
        writer.save(*stream);
        state.write(writer);
        writer.close();
        return stream;
    };
    ESM::ESMReader reader;
    reader.open(save(journal), "journal-before-load");
    ASSERT_EQ(reader.getRecName(), ESM::TrackedQuest::sRecordId);
    reader.getRecHeader();
    Oblivion::Ui::QuestJournal restored;
    restored.readRecord(reader, ESM::TrackedQuest::sRecordId);
    journal.clear();
    EXPECT_TRUE(journal.tracked().isNull());
    EXPECT_EQ(journal.countSavedGameRecords(), 0u);
    EXPECT_EQ(restored.tracked(), quest);
    EXPECT_EQ(restored.countSavedGameRecords(), 1u);

    ESM::ESMReader check;
    check.open(save(restored), "journal-after-load");
    ASSERT_EQ(check.getRecName(), ESM::TrackedQuest::sRecordId);
    check.getRecHeader();
    ESM::TrackedQuest record;
    record.load(check);
    EXPECT_EQ(record.mQuest, quest);
    ASSERT_EQ(record.mDates.size(), 1u);
    EXPECT_EQ(record.mDates.at(entry), first);
}

TEST(OblivionQuestGuidance, LocalMapLabelsEnabledDoorsWithTheDestinationCell)
{
    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(true, false, sameCellTeleportRecords(true, true), 8, false);
    auto& world = fixture.mFixture.mWorld;
    auto& cell = *fixture.mActor.getCell();
    const auto& rules = Oblivion::presentationRules();
    ASSERT_NE(rules.mMapDoors, nullptr);
    std::vector<MWBase::World::DoorMarker> markers;
    rules.mMapDoors(world, cell, markers);
    ASSERT_EQ(markers.size(), 1u);
    EXPECT_EQ(markers.front().name, "Destination Hall");
    EXPECT_FLOAT_EQ(markers.front().x, 128.f);
    EXPECT_FLOAT_EQ(markers.front().y, 0.f);
    const auto* base = world.getStore().search<ESM4::Door>(key(0xd00));
    ASSERT_NE(base, nullptr);
    EXPECT_EQ(markers.front().dest, ESM::RefId(ESM::FormId{ 0xd06, base->mId.mContentFile }));
    auto source = cell.getPtr(ESM::RefId(base->mId));
    ASSERT_FALSE(source.isEmpty());
    source.getRefData().disable();
    markers.clear();
    rules.mMapDoors(world, cell, markers);
    EXPECT_TRUE(markers.empty());
}

TEST(OblivionQuestGuidance, LoadedQuestDrivesTheTargetAndDoorAfterRestore)
{
    ESM4::AIPackage::CTDA atStage{};
    atStage.fnIndex = 58;
    atStage.param1 = 0xe00;
    atStage.compValue = 10.f;
    const auto target = [&](std::uint32_t reference, float stage) {
        auto condition = atStage;
        condition.compValue = stage;
        return sub(ESM::fourCC("QSTA"), bytes(reference) + bytes(0u))
            + sub(ESM::fourCC("CTDA"), bytes(condition));
    };
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("EDID"), std::string("FixtureDelivery\0", 16))
        + sub(ESM::fourCC("FULL"), std::string("Deliver the parcel\0", 19))
        + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{5}))
        + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
        + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{10}))
        + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
        + sub(ESM::fourCC("CNAM"), std::string("Find the recipient.\0", 20))
        + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{30}))
        + sub(ESM::fourCC("QSDT"), std::string(1, '\1'))
        + target(0xd03, 10.f) + target(0xb01, 20.f));

    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        MWClass::ESM4Door::registerSelf();
        SwitchFixture fixture(shifted, false, sameCellTeleportRecords(true, true) + quest, 9, false);
        auto& world = fixture.mFixture.mWorld;
        auto& scripts = *MWWorld::scriptHost(world);
        const auto* definition = world.getStore().search<ESM4::Quest>(key(0xe00));
        ASSERT_NE(definition, nullptr);
        ASSERT_EQ(definition->mTargets.size(), 2u);
        EXPECT_EQ(definition->mTargets[0].mReference, key(0xd03));
        EXPECT_EQ(definition->mTargets[1].mReference, key(0xb01));
        EXPECT_TRUE(definition->mDialogueConditions.empty());
        ASSERT_EQ(definition->mJournalEntries.size(), 3u);
        EXPECT_FALSE(MWWorld::getOblivionQuestObjective(world));
        EXPECT_TRUE(MWWorld::getOblivionJournal(world).empty());

        // Future map targets do not put a blank setup stage in Current
        // Quests. Its script state still counts toward stage conditions.
        scripts.setStage(key(0xe00), 5);
        const auto* setup = scripts.findQuestState(key(0xe00));
        ASSERT_NE(setup, nullptr);
        EXPECT_EQ(setup->mCompletedStages, (std::vector<std::int32_t>{ 5 }));
        EXPECT_FALSE(MWWorld::getOblivionQuestObjective(world));
        EXPECT_TRUE(MWWorld::getOblivionJournal(world).empty());

        scripts.setStage(key(0xe00), 10);
        ESM4::RuntimeState saved;
        scripts.capture(saved);
        const auto objective = MWWorld::getOblivionQuestObjective(world);
        ASSERT_TRUE(objective);
        EXPECT_EQ(objective->mTitle, "Deliver the parcel");
        EXPECT_EQ(objective->mText, "Find the recipient.");
        ASSERT_EQ(objective->mDestinations.size(), 1u);
        ASSERT_TRUE(objective->mDestinations[0].mNearby);
        EXPECT_FLOAT_EQ(objective->mDestinations[0].mNearby->mPosition.x(), 128.f);
        EXPECT_TRUE(objective->mDestinations[0].mNearby->mThroughDoor);
        const auto active = MWWorld::getOblivionJournal(world);
        ASSERT_EQ(active.size(), 1u);
        EXPECT_FALSE(active.front().mFinished);
        ASSERT_EQ(active.front().mSteps.size(), 1u);
        EXPECT_EQ(active.front().mSteps.front().mText, "Find the recipient.");
        const auto debug = MWWorld::getOblivionJournalDebug(world, key(0xe00));
        EXPECT_NE(debug.find("Current stage 10"), std::string::npos);
        EXPECT_NE(debug.find("Stage 30 [completion]"), std::string::npos);

        scripts.restore(saved);
        const auto formId = ESM::FormKeyResolver(world.getContentFiles()).toFormId(key(0xd06));
        ASSERT_TRUE(formId);
        world.getPlayer().setCell(&world.getWorldModel().getCell(ESM::RefId(*formId)));
        const auto inside = MWWorld::getOblivionQuestObjective(world);
        ASSERT_TRUE(inside);
        ASSERT_EQ(inside->mDestinations.size(), 1u);
        ASSERT_TRUE(inside->mDestinations[0].mNearby);
        EXPECT_FLOAT_EQ(inside->mDestinations[0].mNearby->mPosition.x(), 1280.f);
        EXPECT_FALSE(inside->mDestinations[0].mNearby->mThroughDoor);

        ESM4::RuntimeState after;
        scripts.capture(after);
        EXPECT_EQ(saved.mQuests, after.mQuests);
        const auto restored = MWWorld::getOblivionJournal(world);
        ASSERT_EQ(restored.size(), 1u);
        EXPECT_EQ(restored.front().mSteps.front().mText, "Find the recipient.");

        scripts.setStage(key(0xe00), 30);
        ASSERT_TRUE(scripts.findQuestState(key(0xe00))->mRunning);
        EXPECT_FALSE(MWWorld::getOblivionQuestObjective(world, key(0xe00)));
        const auto finished = MWWorld::getOblivionJournal(world);
        ASSERT_EQ(finished.size(), 1u);
        EXPECT_TRUE(finished.front().mFinished);
        ASSERT_EQ(finished.front().mSteps.size(), 1u);
    }
}

TEST(OblivionQuestGuidance, PrefersTrackedThenDestinationsThenTextAndBreaksPriorityTiesByFormKey)
{
    const auto quest = [](unsigned id, char priority, bool hasDestination, bool hideInside = false,
                           char flags = 0) {
        auto data = sub(ESM::fourCC("FULL"), std::string("Delivery\0", 9))
            + sub(ESM::fourCC("DATA"), std::string{ flags, priority })
            + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{10}))
            + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("CNAM"), std::string("Find the guide.\0", 16));
        if (hasDestination)
            data += sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u));
        if (hideInside)
        {
            ESM4::AIPackage::CTDA outside{};
            outside.fnIndex = 67; // GetInCell, evaluated on the player
            outside.param1 = 0xb04;
            data += sub(ESM::fourCC("CTDA"), bytes(outside));
        }
        return record(ESM4::REC_QUST, id, data);
    };
    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(false, false, sameCellTeleportRecords(true, true)
        + quest(0xe10, 90, false) + quest(0xe12, 50, true) + quest(0xe11, 50, true)
        + quest(0xe13, 70, true, true)
        + quest(0xe14, 100, true, false, ESM4::Quest::Flag_StartGameEnabled), 12, false);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto* background = scripts.findQuestState(key(0xe14));
    ASSERT_TRUE(background);
    ASSERT_TRUE(background->mRunning);
    ASSERT_TRUE(background->mCompletedStages.empty());
    EXPECT_FALSE(MWWorld::getOblivionQuestObjective(world));
    scripts.setStage(key(0xe10), 10);
    const auto expectQuest = [&](unsigned id, ESM::FormKey tracked = {}) {
        auto result = MWWorld::getOblivionQuestObjective(world, tracked);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->mQuest, key(id));
    };
    expectQuest(0xe10);
    scripts.setStage(key(0xe12), 10);
    scripts.setStage(key(0xe11), 10);
    expectQuest(0xe11);
    expectQuest(0xe10, key(0xe10));
    expectQuest(0xe12, key(0xe12));
    scripts.setStage(key(0xe13), 10);
    expectQuest(0xe13);
    EXPECT_TRUE(MWWorld::getOblivionQuestObjective(world)->mDestinations.empty());
    scripts.setStage(key(0xe14), 0);
    expectQuest(0xe14);
}

TEST(OblivionQuestGuidance, CompletingTheSelectionLeavesGuidanceEmptyUntilTheNextNoteOrSelection)
{
    const auto quest = [](unsigned id) {
        return record(ESM4::REC_QUST, id, sub(ESM::fourCC("FULL"), std::string("Delivery\0", 9))
            + sub(ESM::fourCC("DATA"), std::string{0, 50})
            + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{10}))
            + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("CNAM"), std::string("Find the guide.\0", 16))
            + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{20}))
            + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("CNAM"), std::string("Look inside.\0", 13))
            + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{30}))
            + sub(ESM::fourCC("QSDT"), std::string(1, '\1'))
            + sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u)));
    };
    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(false, false, sameCellTeleportRecords(true, true)
        + quest(0xe10) + quest(0xe11) + quest(0xe12), 10, false);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto selected = key(0xe11);
    const auto next = key(0xe12);
    scripts.setStage(selected, 10);
    EXPECT_TRUE(MWWorld::shouldTrackOblivionQuestUpdate(world, {}, selected));
    scripts.setStage(key(0xe10), 10);
    scripts.setStage(next, 10);
    EXPECT_FALSE(MWWorld::shouldTrackOblivionQuestUpdate(world, {}, next));
    EXPECT_FALSE(MWWorld::shouldTrackOblivionQuestUpdate(world, selected, next));
    EXPECT_TRUE(MWWorld::shouldTrackOblivionQuestUpdate(world, selected, selected));
    scripts.setStage(selected, 30);
    EXPECT_FALSE(MWWorld::getOblivionQuestObjective(world, selected));
    ASSERT_TRUE(MWWorld::getOblivionQuestObjective(world));
    EXPECT_EQ(MWWorld::getOblivionQuestObjective(world)->mQuest, key(0xe10));
    scripts.setStage(next, 20);
    EXPECT_TRUE(MWWorld::shouldTrackOblivionQuestUpdate(world, selected, next));
    auto objective = MWWorld::getOblivionQuestObjective(world, next);
    ASSERT_TRUE(objective);
    EXPECT_EQ(objective->mQuest, next);
    EXPECT_EQ(objective->mText, "Look inside.");
}

TEST(OblivionQuestGuidance, EnteringQuestDoorKeepsNewExplorationStageAheadOfAnUnrelatedMarker)
{
    ESM4::AIPackage::CTDA stageTen{};
    stageTen.fnIndex = ESM4::FUN_GetStage;
    stageTen.param1 = 0xe10;
    stageTen.compValue = 10.f;
    const auto exploration = record(ESM4::REC_QUST, 0xe10,
        sub(ESM::fourCC("FULL"), std::string("Explore\0", 8)) + sub(ESM::fourCC("DATA"), std::string{0, 70})
        + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{20}))
        + sub(ESM::fourCC("QSDT"), std::string(1, '\0')) + sub(ESM::fourCC("CNAM"), std::string("Look inside.\0", 13))
        + sub(ESM::fourCC("QSTA"), bytes(0xd01u) + bytes(0u)) + sub(ESM::fourCC("CTDA"), bytes(stageTen)));
    const auto other = record(ESM4::REC_QUST, 0xe11,
        sub(ESM::fourCC("FULL"), std::string("Delivery\0", 9)) + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u)));
    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(false, false, sameCellTeleportRecords(true, true) + exploration + other, 10, false);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    scripts.setStage(key(0xe11), 10);
    scripts.setStage(key(0xe10), 10);
    const ESM::FormKeyResolver ids(world.getContentFiles());
    world.getPlayer().setCell(&world.getWorldModel().getCell(ESM::RefId(*ids.toFormId(key(0xd06)))));
    scripts.setStage(key(0xe10), 20);
    const auto objective = MWWorld::getOblivionQuestObjective(world);
    ASSERT_TRUE(objective);
    EXPECT_EQ(objective->mQuest, key(0xe10));
    EXPECT_EQ(objective->mText, "Look inside.");
    EXPECT_TRUE(objective->mDestinations.empty());
}

TEST(OblivionQuestGuidance, UsesTheReachableTeleportBetweenDisconnectedPassagesInOneCell)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool reachesTarget : { false, true })
    {
        // A sparse corridor can put an XTEL landing well beyond the nearest
        // waypoint. That landing still belongs to its own passage.
        SwitchFixture fixture(false, false, sameCellTeleportRecords(reachesTarget, false, false, {}, 0, -900.f),
            6, false);
        auto& world = fixture.mFixture.mWorld;
        const auto destination = MWMechanics::packageService(world)->questDestination(key(0xd03), world.getPlayerPtr());
        ASSERT_EQ(destination.mNearby.has_value(), reachesTarget);
        if (reachesTarget)
        {
            EXPECT_TRUE(destination.mNearby->mThroughDoor);
            EXPECT_FLOAT_EQ(destination.mNearby->mPosition.x(), 128.f);
        }
    }
}

TEST(OblivionQuestGuidance, RoutesThroughALockedDoorWhenThePlayerHasItsKey)
{
    MWClass::ESM4Door::registerSelf();
    MWClass::Miscellaneous::registerSelf();
    const auto keyRecord = record(ESM::fourCC("KEYM"), 0xd08,
        sub(ESM::fourCC("EDID"), std::string("TestDoorKey\0", 12))
        + sub(ESM::fourCC("FULL"), std::string("Door Key\0", 9)));
    SwitchFixture fixture(true, false, sameCellTeleportRecords(true, true, false, {}, 0xd08) + keyRecord, 9, false);
    auto& world = fixture.mFixture.mWorld;
    const auto& ai = *MWMechanics::packageService(world);
    const auto target = key(0xd03);
    EXPECT_FALSE(ai.questDestination(target, world.getPlayerPtr()).mNearby);

    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xd08), 1, {}, false), 1);
    const auto destination = ai.questDestination(target, world.getPlayerPtr());
    ASSERT_TRUE(destination.mNearby);
    EXPECT_FLOAT_EQ(destination.mNearby->mPosition.x(), 128.f);

    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xd08), -1, {}, false), 1);
    EXPECT_FALSE(ai.questDestination(target, world.getPlayerPtr()).mNearby);
}

TEST(OblivionQuestGuidance, ItemCountChangesMarkersWithoutRewritingTheJournal)
{
    MWClass::Miscellaneous::registerSelf();
    const auto item = record(ESM::fourCC("KEYM"), 0xd08,
        sub(ESM::fourCC("EDID"), std::string("TestDoorKey\0", 12))
            + sub(ESM::fourCC("FULL"), std::string("Door Key\0", 9)));
    ESM4::AIPackage::CTDA holding{};
    holding.fnIndex = ESM4::FUN_GetItemCount;
    holding.param1 = 0xd08;
    holding.compValue = 1.f;
    const auto condition = sub(ESM::fourCC("CTDA"), bytes(holding));
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("FULL"), std::string("Key\0", 4)) + sub(ESM::fourCC("DATA"), std::string{ 0, 50 })
            + sub(ESM::fourCC("INDX"), bytes(std::uint16_t{ 20 })) + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("CNAM"), std::string("Found\0", 6)) + condition
            + sub(ESM::fourCC("QSTA"), bytes(0xb02u) + bytes(0u)) + condition);
    SwitchFixture fixture(true, false, item + quest, 2, false);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto check = [&](bool visible, const char* text) {
        const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe00));
        ASSERT_TRUE(objective);
        EXPECT_EQ(objective->mDestinations.size(), visible ? 1u : 0u);
        EXPECT_EQ(objective->mText, text);
    };
    scripts.setStage(key(0xe00), 10);
    check(false, "");
    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xd08), 1, {}, false), 1);
    check(true, "");
    scripts.setStage(key(0xe00), 20);
    check(true, "Found");
    ASSERT_EQ(MWWorld::Game::changePlayerInventory(world, key(0xd08), -1, {}, false), 1);
    check(false, "Found");
}

TEST(OblivionQuestGuidance, TestsTheLifeOfTheNamedContactEvenAfterUnloading)
{
    ESM4::AIPackage::CTDA alive{};
    alive.fnIndex = ESM4::FUN_GetDead;
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("FULL"), std::string("Contact\0", 8))
            + sub(ESM::fourCC("DATA"), std::string{ 0, 50 })
            + sub(ESM::fourCC("QSTA"), bytes(0xa00u) + bytes(0u))
            + sub(ESM::fourCC("CTDA"), bytes(alive)));
    SwitchFixture fixture(true, false, quest, 1, false);
    auto& world = fixture.mFixture.mWorld;
    MWWorld::scriptHost(world)->setStage(key(0xe00), 10);
    const auto check = [&](bool visible) {
        const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe00));
        ASSERT_TRUE(objective);
        EXPECT_EQ(objective->mDestinations.size(), visible ? 1u : 0u);
    };
    check(true);
    ASSERT_TRUE(MWWorld::Game::killActor(world, fixture.mActor, {}));
    check(false);
    world.getWorldModel().deregisterLiveCellRef(*fixture.mActor.mRef);
    check(false);
}

TEST(OblivionQuestGuidance, IslesDoorUsesThePlayersRealmEvenWhenTheCurrentCellDoesNotChange)
{
    ESM4::AIPackage::CTDA outside{};
    outside.fnIndex = ESM4::FUN_GetPlayerInSEWorld;
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("FULL"), std::string("Door\0", 5))
            + sub(ESM::fourCC("DATA"), std::string{ 0, 50 })
            + sub(ESM::fourCC("QSTA"), bytes(0xb02u) + bytes(0u))
            + sub(ESM::fourCC("CTDA"), bytes(outside)));
    SwitchFixture fixture(false, false, quest, 1, false);
    auto& world = fixture.mFixture.mWorld;
    MWWorld::scriptHost(world)->setStage(key(0xe00), 10);
    const auto check = [&](bool visible) {
        const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe00));
        ASSERT_TRUE(objective);
        ASSERT_EQ(objective->mDestinations.size(), visible ? 1u : 0u);
        if (visible)
        {
            EXPECT_TRUE(objective->mDestinations.front().mNearby);
        }
    };
    check(false); // No native player state yet.
    ASSERT_TRUE(fixture.initializePlayer());
    const auto settings = MWWorld::resolveOblivionPlayerDynamicBaseSettings(world.getStore());
    for (const bool inside : { false, true, false })
    {
        MWMechanics::combatService(world)->setPlayerInShiveringIsles(world.getPlayer(), inside, settings);
        check(!inside);
    }
}

TEST(OblivionQuestGuidance, SwitchesTargetsUsingAnAuthoredCellCondition)
{
    const auto target = [](unsigned reference, float inCell) {
        ESM4::AIPackage::CTDA condition{};
        condition.fnIndex = ESM4::FUN_GetInCellParam;
        condition.compValue = inCell;
        condition.param1 = 0xb04;
        // With no explicit reference, the condition tests the quest subject (player).
        return sub(ESM::fourCC("QSTA"), bytes(reference) + bytes(0u))
            + sub(ESM::fourCC("CTDA"), bytes(condition));
    };
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("FULL"), std::string("Find the guide\0", 15))
        + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + target(0xb02, 1.f) + target(0xd03, 0.f));

    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(true, false, sameCellTeleportRecords(true, true) + quest, 9, false);
    auto& world = fixture.mFixture.mWorld;
    MWWorld::scriptHost(world)->setStage(key(0xe00), 10);
    const auto expectMarker = [&](float x) {
        const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe00));
        ASSERT_TRUE(objective);
        ASSERT_EQ(objective->mDestinations.size(), 1u);
        ASSERT_TRUE(objective->mDestinations.front().mNearby);
        EXPECT_FLOAT_EQ(objective->mDestinations.front().mNearby->mPosition.x(), x);
    };
    expectMarker(0.f);
    const ESM::FormKeyResolver ids(world.getContentFiles());
    world.getPlayer().setCell(&world.getWorldModel().getCell(ESM::RefId(*ids.toFormId(key(0xd06)))));
    expectMarker(1280.f);
}

TEST(OblivionQuestGuidance, CellParamTestsThePlacedReferenceAgainstTheCellNamePrefix)
{
    ESM4::AIPackage::CTDA condition{};
    condition.fnIndex = ESM4::FUN_GetInCellParam;
    condition.compValue = 1.f;
    condition.param1 = 0xe01; // "Teleport" matches TeleportDestination.
    condition.param2 = 0xd03; // Placed object in the other room.
    const auto prefixCell = record(ESM4::REC_CELL, 0xe01,
        sub(ESM::fourCC("EDID"), std::string("teleport\0", 9))
        + sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior})));
    const auto prefix = bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + prefixCell.size()))
        + bytes(static_cast<unsigned>(ESM4::REC_CELL)) + bytes(0u) + bytes(0u) + prefixCell;
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("FULL"), std::string("Find the book\0", 14))
        + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u)) + sub(ESM::fourCC("CTDA"), bytes(condition)));
    MWClass::ESM4Door::registerSelf();
    SwitchFixture fixture(true, false, sameCellTeleportRecords(true, true) + prefix + quest, 10, false);
    auto& world = fixture.mFixture.mWorld;
    MWWorld::scriptHost(world)->setStage(key(0xe00), 15);
    const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe00));
    ASSERT_TRUE(objective);
    ASSERT_EQ(objective->mDestinations.size(), 1u);
    ASSERT_TRUE(objective->mDestinations.front().mNearby);
    EXPECT_FLOAT_EQ(objective->mDestinations.front().mNearby->mPosition.x(), 128.f);
}

TEST(OblivionQuestGuidance, TracesThroughACityWorldspaceToTheApproachGate)
{
    const auto group = [](unsigned kind, unsigned label, const std::string& data) {
        return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
            + bytes(label) + bytes(kind) + bytes(0u) + data;
    };
    const auto door = [](unsigned id, float x, unsigned destination, float landing = 0.f) {
        return record(ESM4::REC_REFR, id, sub(ESM::fourCC("NAME"), bytes(0xd00u))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{ x, 0, 0, 0, 0, 0 }))
            + sub(ESM::fourCC("XTEL"), bytes(destination) + bytes(std::array<float, 6>{ landing })));
    };
    const auto exterior = [&](unsigned world, unsigned cell, unsigned parent, const std::string& doors) {
        const auto cellRecord = record(ESM4::REC_CELL, cell,
            sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ 0 }))
            + sub(ESM::fourCC("XCLC"), bytes(std::array<std::int32_t, 2>{})));
        auto data = sub(ESM::fourCC("DATA"), std::string(1, '\0'));
        if (parent)
            data += sub(ESM::fourCC("WNAM"), bytes(parent));
        return record(ESM4::REC_WRLD, world, data)
            + group(1, world, group(4, 0, group(5, 0, cellRecord + group(6, cell, group(9, cell, doors)))));
    };
    const auto worlds = group(0, ESM4::REC_WRLD,
        exterior(0xe20, 0xe21, 0, door(0xe22, 90.f, 0xe32))
        + exterior(0xe30, 0xe31, 0xe20, door(0xe32, 170.f, 0xe22) + door(0xe33, 250.f, 0xd02)));
    const auto room = group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xe50,
        sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior})))
        + group(6, 0xe50, group(9, 0xe50, door(0xe51, 40.f, 0xe22, 98.f)))
        + record(ESM4::REC_CELL, 0xe60, sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior})))
        + group(6, 0xe60, group(9, 0xe60, door(0xe61, 10.f, 0xe61) + door(0xe62, 20.f, 0xe51))));
    const auto quest = record(ESM4::REC_QUST, 0xe40,
        sub(ESM::fourCC("FULL"), std::string("Find the recipient\0", 19))
        + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u)));

    MWClass::ESM4Door::registerSelf();
    const auto gated = [](unsigned id, unsigned function, unsigned parameter) {
        ESM4::AIPackage::CTDA condition{};
        condition.fnIndex = function;
        condition.param1 = parameter;
        condition.compValue = 1.f;
        return record(ESM4::REC_QUST, id,
            sub(ESM::fourCC("FULL"), std::string("Gate\0", 5))
                + sub(ESM::fourCC("DATA"), std::string{ 0, 50 })
                + sub(ESM::fourCC("QSTA"), bytes(0xd03u) + bytes(0u))
                + sub(ESM::fourCC("CTDA"), bytes(condition)));
    };
    SwitchFixture fixture(true, false, sameCellTeleportRecords(true, true) + worlds + room + quest
            + gated(0xe41, ESM4::FUN_GetInWorldspace, 0xe30) + gated(0xe42, ESM4::FUN_IsInInterior, 0),
        23, false);
    auto& world = fixture.mFixture.mWorld;
    MWWorld::scriptHost(world)->setStage(key(0xe40), 10);
    MWWorld::scriptHost(world)->setStage(key(0xe41), 10);
    MWWorld::scriptHost(world)->setStage(key(0xe42), 10);
    const ESM::FormKeyResolver ids(world.getContentFiles());
    const auto checkMarker = [&](unsigned cell, unsigned space, float x, unsigned mapSpace, float mapX) {
        world.getPlayer().setCell(&world.getWorldModel().getCell(ESM::RefId(*ids.toFormId(key(cell)))));
        ObScript::RuntimeContext context;
        context.mSelf = ESM::FormKey::dynamic("player", 1);
        for (const unsigned candidate : {0xe20u, 0xe30u})
        {
            const ObScript::Value argument = ObScript::ReferenceValue{key(candidate), {}};
            EXPECT_EQ(ObScript::asInteger(MWWorld::scriptHost(world)->call(
                          "GetInWorldspace", {}, {argument}, context, {})), candidate == space);
        }
        const auto city = MWWorld::getOblivionQuestObjective(world, key(0xe41));
        const auto interior = MWWorld::getOblivionQuestObjective(world, key(0xe42));
        ASSERT_TRUE(city);
        ASSERT_TRUE(interior);
        EXPECT_EQ(city->mDestinations.size(), space == 0xe30 ? 1u : 0u);
        EXPECT_EQ(interior->mDestinations.size(), space == 0xe50 ? 1u : 0u);
        const auto objective = MWWorld::getOblivionQuestObjective(world, key(0xe40));
        ASSERT_TRUE(objective);
        ASSERT_EQ(objective->mDestinations.size(), 1u);
        const auto& destination = objective->mDestinations.front();
        ASSERT_TRUE(destination.mNearby);
        ASSERT_TRUE(destination.mWorldMap);
        EXPECT_EQ(destination.mNearby->mSpace, ESM::RefId(*ids.toFormId(key(space))));
        EXPECT_EQ(destination.mWorldMap->mSpace, ESM::RefId(*ids.toFormId(key(mapSpace))));
        EXPECT_FLOAT_EQ(destination.mNearby->mPosition.x(), x);
        EXPECT_FLOAT_EQ(destination.mWorldMap->mPosition.x(), mapX);
    };
    checkMarker(0xe50, 0xe50, 40.f, 0xe20, 90.f);
    checkMarker(0xe21, 0xe20, 90.f, 0xe20, 90.f);
    checkMarker(0xe31, 0xe30, 250.f, 0xe30, 250.f);

    const auto* ai = MWMechanics::packageService(world);
    const ESM::RefId atlas(*ids.toFormId(key(0xe20)));
    const auto landing = ai->interiorMapPosition(key(0xe60), atlas);
    ASSERT_TRUE(landing);
    EXPECT_FLOAT_EQ(landing->x(), 98.f);
    EXPECT_FALSE(ai->interiorMapPosition(key(0xe60), ESM::RefId(*ids.toFormId(key(0xe30)))));
    EXPECT_FALSE(ai->interiorMapPosition(key(0xd06), atlas));
}

TEST(OblivionQuestGuidance, JournalKeepsEarnedBranchAndOrderAcrossSaveAndRestore)
{
    ESM4::AIPackage::CTDA condition{};
    condition.fnIndex = 58;
    condition.param1 = 0xe00;
    condition.compValue = 20.f;
    const auto stage = [](std::uint16_t number) { return sub(ESM::fourCC("INDX"), bytes(number)); };
    const auto entry = [](std::string text) {
        return sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
            + sub(ESM::fourCC("CNAM"), text + '\0');
    };
    const auto quest = record(ESM4::REC_QUST, 0xe00,
        sub(ESM::fourCC("EDID"), std::string("BranchingQuest\0", 15))
        + sub(ESM::fourCC("FULL"), std::string("Branching quest\0", 16))
        + sub(ESM::fourCC("DATA"), std::string{0, 50})
        + stage(10) + entry("An earned step.")
        + stage(20) + entry("A conditional branch.") + sub(ESM::fourCC("CTDA"), bytes(condition))
        + stage(30) + entry("An unreached step.")
        + stage(40) + sub(ESM::fourCC("QSDT"), std::string(1, '\0')));
    SwitchFixture fixture(false, false, quest, 9, false);
    auto& world = fixture.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    scripts.setStage(key(0xe00), 20);
    scripts.setStage(key(0xe00), 10);
    scripts.setStage(key(0xe00), 10);
    scripts.setStage(key(0xe00), 40);

    auto saved = MWWorld::Game::captureRuntimeState(world);
    scripts.clear();
    scripts.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));

    const auto journal = MWWorld::getOblivionJournal(world);
    ASSERT_EQ(journal.size(), 1u);
    EXPECT_FALSE(journal.front().mIncompleteHistory);
    ASSERT_EQ(journal.front().mSteps.size(), 2u);
    EXPECT_EQ(journal.front().mSteps[0].mText, "A conditional branch.");
    EXPECT_EQ(journal.front().mSteps[1].mText, "An earned step.");
    const auto debug = MWWorld::getOblivionJournalDebug(world, key(0xe00));
    EXPECT_NE(debug.find("Reached stages 10 20 40"), std::string::npos);
    EXPECT_NE(debug.find("Stage 30"), std::string::npos);
    EXPECT_NE(debug.find("An unreached step."), std::string::npos);

    for (auto& savedQuest : saved.mQuests)
        savedQuest.mJournal.clear();
    saved.mVersion = 106;
    scripts.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
    const auto legacy = MWWorld::getOblivionJournal(world);
    ASSERT_EQ(legacy.size(), 1u);
    EXPECT_TRUE(legacy.front().mIncompleteHistory);
    ASSERT_EQ(legacy.front().mSteps.size(), 1u);
    EXPECT_EQ(legacy.front().mSteps.front().mText, "An earned step.");

    auto overridden = *world.getStore().search<ESM4::Quest>(key(0xe00));
    overridden.mJournalEntries.front().mText = "The winning record's note.";
    world.getStore().getWritable<ESM4::Quest>().insertStatic(overridden, key(0xe00));
    const auto current = MWWorld::getOblivionJournal(world);
    ASSERT_EQ(current.size(), 1u);
    ASSERT_EQ(current.front().mSteps.size(), 1u);
    EXPECT_EQ(current.front().mSteps.front().mText, "The winning record's note.");
}

TEST(OblivionTutorialDoor, SameCellTeleportBridgesComponentsAndRestartsBeforeDoorWithoutEarlyCompletion)
{
    for (bool shifted : {false,true}) for (bool reachableExit : {false,true})
    {
        SCOPED_TRACE(shifted);
        SCOPED_TRACE(reachableExit);
        SwitchFixture f(shifted,false,sameCellTeleportRecords(reachableExit),6);
        auto& world = f.mFixture.mWorld;
        auto& ai = *MWMechanics::packageService(world);
        const auto actor = f.mActor.getCellRef().getFormKey();
        ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        for (int i=0;i<80 && ai.state(actor)->mPhase != ESM4::PackagePhase::Door;++i)
            ai.updateUnloaded(.25f);
        if (!reachableExit)
        {
            EXPECT_NE(ai.state(actor)->mPhase,ESM4::PackagePhase::Door);
            EXPECT_TRUE(ai.state(actor)->mLastTransitionDoor.isNull());
            EXPECT_LT(ai.state(actor)->mLastValidPosition.pos[0],256);
            continue;
        }
        ASSERT_EQ(ai.state(actor)->mPhase,ESM4::PackagePhase::Door);
        EXPECT_EQ(ai.state(actor)->mDoor,key(0xd01));
        auto saved = f.capture();
        EXPECT_TRUE(saved.mPendingPackageDone.empty());
        ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        for (int i=0;i<4 && ai.state(actor)->mLastTransitionDoor.isNull();++i) ai.updateUnloaded(.25f);
        ASSERT_EQ(ai.state(actor)->mLastTransitionDoor,key(0xd01));
        EXPECT_EQ(ai.state(actor)->mCell,key(0xb04));
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[0],1024);
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[2],0); // XTEL landing, not model origin160.
        EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
        for (int i=0;i<80 && f.capture().mPendingPackageDone.empty();++i) ai.updateUnloaded(.25f);
        const auto complete = f.capture();
        ASSERT_EQ(complete.mPendingPackageDone.size(),1u);
        EXPECT_EQ(complete.mPendingPackageDone.front().mPackage,key(0xd05));
        EXPECT_NEAR(ai.state(actor)->mLastValidPosition.pos[0],1280,64);
        EXPECT_EQ(ai.state(actor)->mLastTransitionDoor,key(0xd01));
    }
}

namespace
{
    struct BoundDefinitionFixture : SwitchFixture
    {
        explicit BoundDefinitionFixture(bool shifted, std::uint32_t weaponEffect = ESM4::EFI_BWMA)
            : SwitchFixture(shifted)
        {
            auto& store = mFixture.mWorld.getStore();
            auto npc = *store.search<ESM4::Npc>(key(0x800));
            const auto file = npc.mId.mContentFile;
            ESM4::Armor armor{}; armor.mId = {0xe10,file}; armor.mArmorFlags = 0x003c;
            armor.mData.health = 1500; store.getWritable<ESM4::Armor>().insertStatic(armor,key(0xe10));
            armor.mId = {0xe11,file}; armor.mArmorFlags = 0x0003; armor.mData.health = 750;
            store.getWritable<ESM4::Armor>().insertStatic(armor,key(0xe11));
            ESM4::Weapon weapon{}; weapon.mId = {0xe12,file}; weapon.mData.health = 4200;
            store.getWritable<ESM4::Weapon>().insertStatic(weapon,key(0xe12));
            const std::array<std::uint32_t,3> codes{ESM4::EFI_MYTH,ESM4::EFI_MYHL,weaponEffect};
            ESM4::Spell spell{}; spell.mId = {0xe00,file}; spell.mFormKey = key(0xe00);
            spell.mData = ESM4::SpellData{4,0,0,1,{}};
            for (unsigned i=0;i<3;++i)
            {
                ESM4::EffectSetting effect{}; effect.mId = {0xe20+i,file}; effect.mFormKey = key(0xe20+i);
                effect.mEffectCode = codes[i]; effect.mData.emplace();
                effect.mData->mFlags = i==2 ? 0x12912 : 0x22112;
                effect.mData->mAssociatedForm = key(0xe10+i);
                store.getWritable<ESM4::EffectSetting>().insertStatic(effect,key(0xe20+i));
                ESM4::SpellEffect input{}; input.mId = codes[i]; input.mDuration = 1000;
                input.mActorValue = 8; // Associated items, never Health VMOD.
                spell.mEffects.push_back(input);
            }
            store.getWritable<ESM4::Spell>().insertStatic(spell,key(0xe00));
            npc.mSpell = {spell.mId,spell.mId}; // Multiple sources must not duplicate grants.
            store.getWritable<ESM4::Npc>().insertStatic(npc,key(0x800));
        }
    };

    struct LiveBoundFixture : BoundDefinitionFixture
    {
        explicit LiveBoundFixture(bool shifted) : BoundDefinitionFixture(shifted)
        {
            MWClass::Armor::registerSelf();
            MWClass::Weapon::registerSelf();
            auto& store = mFixture.mWorld.getStore();
            for (unsigned i = 0; i < 2; ++i)
            {
                const auto& native = *store.get<ESM4::Armor>().searchStatic(key(0xe10+i));
                ESM::Armor armor;
                armor.blank();
                armor.mId = ESM::RefId(native.mId);
                armor.mData.mType = i ? ESM::Armor::Helmet : ESM::Armor::Cuirass;
                armor.mData.mHealth = native.mData.health;
                store.insertStatic(armor);
            }
            ESM::Weapon weapon;
            weapon.blank();
            weapon.mId = ESM::RefId(store.get<ESM4::Weapon>().searchStatic(key(0xe12))->mId);
            weapon.mData.mType = ESM::Weapon::BluntOneHand;
            weapon.mData.mHealth = 4200;
            store.insertStatic(weapon);
        }
    };
}

TEST(OblivionBoundItems, AbilityDefinitionsResolveItemsAndSlotsWithoutVmodOrDurationReinterpretation)
{
    for (bool shifted : {false,true})
    for (const auto weaponEffect : {ESM4::EFI_BWMA, ESM4::EFI_BWDA})
    {
        BoundDefinitionFixture f(shifted, weaponEffect); auto& store = f.mFixture.mWorld.getStore();
        const auto inputs = MWWorld::resolveOblivionNpcBoundAbilityInputs(store,key(0x800));
        ASSERT_EQ(inputs.size(),1u); EXPECT_EQ(inputs.front().mSpell,key(0xe00));
        ASSERT_EQ(inputs.front().mEffects.size(),3u);
        const std::array<double,3> health{1500,750,4200};
        const std::array<std::uint32_t,3> slots{0x3c,3,ESM4::InventorySlotWeapon};
        for (unsigned i=0;i<3;++i)
        {
            const auto& effect = inputs.front().mEffects[i];
            EXPECT_EQ(effect.mEffectIndex,i); EXPECT_EQ(effect.mItem.mBase,key(0xe10+i));
            EXPECT_EQ(effect.mItem.mBoundSource,(ESM4::BoundItemSource{key(0xe00),i}));
            EXPECT_EQ(effect.mItem.mCount,1); EXPECT_EQ(effect.mItem.mCondition,health[i]);
            EXPECT_EQ(effect.mItem.mEquippedSlots,slots[i]); EXPECT_TRUE(effect.mItem.mOwner.isNull());
        }
        auto spell = *store.get<ESM4::Spell>().searchStatic(key(0xe00));
        for (auto& effect : spell.mEffects) effect.mDuration=0;
        store.getWritable<ESM4::Spell>().insertStatic(spell,key(0xe00));
        EXPECT_EQ(MWWorld::resolveOblivionNpcBoundAbilityInputs(store,key(0x800)),inputs);
        for (unsigned type : {0u,1u})
        {
            spell.mData->mType=type; store.getWritable<ESM4::Spell>().insertStatic(spell,key(0xe00));
            EXPECT_TRUE(MWWorld::resolveOblivionNpcBoundAbilityInputs(store,key(0x800)).empty());
        }
    }
}

TEST(OblivionBoundItems, PlayerSpellsRequireCompatibleTemporaryItemsWithOneExpiry)
{
    BoundDefinitionFixture fixture(true, ESM4::EFI_BWBO);
    auto& store = fixture.mFixture.mWorld.getStore();
    auto spell = *store.get<ESM4::Spell>().searchStatic(key(0xe00));
    spell.mData->mType = ESM4::SpellData::Spell;
    spell.mEffects.resize(2);
    spell.mEffects[0].mId = ESM4::EFI_BWBO;
    spell.mEffects[1].mId = ESM4::EFI_BACU;
    const auto admitted = [&] {
        store.getWritable<ESM4::Spell>().insertStatic(spell, spell.mFormKey);
        return MWWorld::supportsPlayerBoundSpell(store, spell.mFormKey);
    };
    EXPECT_FALSE(admitted());
    auto armor = *store.get<ESM4::EffectSetting>().searchStatic(key(0xe20));
    armor.mEffectCode = ESM4::EFI_BACU;
    store.getWritable<ESM4::EffectSetting>().insertStatic(armor, armor.mFormKey);
    ASSERT_TRUE(admitted());
    spell.mEffects[0].mDuration -= 1;
    EXPECT_FALSE(admitted());
    spell.mEffects[0].mDuration += 1;
    spell.mEffects[0].mRange = ESM4::SpellEffect::Touch;
    EXPECT_FALSE(admitted());
    spell.mEffects[0] = spell.mEffects[1];
    EXPECT_FALSE(admitted());
    spell.mEffects.resize(1);
    ASSERT_TRUE(admitted());
    spell.mEffects[0].mDuration = 0;
    EXPECT_FALSE(admitted());
}

TEST(OblivionBoundItems, CombatPowerStartsOnceAndExpiresWithItsSavedLifetime)
{
    LiveBoundFixture f(false);
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto spell = *store.get<ESM4::Spell>().searchStatic(key(0xe00));
    spell.mData->mType = 3;
    spell.mData->mCost = 0;
    spell.mData->mFlags = 1;
    for (auto& effect : spell.mEffects) effect.mDuration = 10;
    store.getWritable<ESM4::Spell>().insertStatic(spell, key(0xe00));
    MWWorld::Game::updateBoundEquipment(world, f.mActor);
    const auto ordinary = MWWorld::Game::captureInventory(world, f.mActor);
    MWWorld::Game::updateBoundEquipment(world, f.mActor, true);
    ASSERT_EQ(MWWorld::Game::captureInventory(world, f.mActor).size(), ordinary.size() + 3);
    MWWorld::Game::advanceBoundEquipment(world, 6);
    const auto saved = MWWorld::Game::captureRuntimeState(world);
    const auto actor = f.mActor.getCellRef().getFormKey();
    const auto ref = std::find_if(saved.mReferences.begin(), saved.mReferences.end(),
        [&](const auto& row) { return row.mKey == actor; });
    ASSERT_NE(ref, saved.mReferences.end());
    EXPECT_EQ(std::get<double>(ref->mCustomState.at("native.bound_power.remaining_seconds")), 4.);
    EXPECT_NO_THROW(MWWorld::validateOblivionBoundEquipment(
        saved, store, ESM::FormKeyResolver(world.getContentFiles())));
    MWWorld::Game::updateBoundEquipment(world, f.mActor, true);
    world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
    ASSERT_TRUE(world.getWorldModel().getPtr(f.mActor.getCellRef().getRefNum()).isEmpty());
    MWWorld::Game::advanceBoundEquipment(world, 4);
    EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), ordinary);
    EXPECT_FALSE(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities.contains(actor));
}

TEST(OblivionBoundItems, MalformedOrUnsupportedAssociatedItemDefinitionsReject)
{
    for (unsigned scenario=0;scenario<6;++scenario)
    {
        SCOPED_TRACE(scenario);
        BoundDefinitionFixture f(false); auto& store = f.mFixture.mWorld.getStore();
        auto effect = *store.get<ESM4::EffectSetting>().searchStatic(key(0xe20));
        auto spell = *store.get<ESM4::Spell>().searchStatic(key(0xe00));
        if (scenario==0) effect.mData->mAssociatedForm=key(0xdead);
        if (scenario==1) effect.mData->mFlags=0x12912; // Weapon association for MYTH armor.
        if (scenario==2) spell.mEffects.front().mRange=1;
        if (scenario==3) spell.mEffects.front().mArea=1;
        if (scenario==4) spell.mEffects.push_back({ESM4::EFI_FOHE,1,0,0,0,8,{}});
        if (scenario==5)
        {
            auto armor = *store.get<ESM4::Armor>().searchStatic(key(0xe11));
            armor.mArmorFlags=0x003c; store.getWritable<ESM4::Armor>().insertStatic(armor,key(0xe11));
        }
        store.getWritable<ESM4::EffectSetting>().insertStatic(effect,key(0xe20));
        store.getWritable<ESM4::Spell>().insertStatic(spell,key(0xe00));
        EXPECT_THROW(MWWorld::resolveOblivionNpcBoundAbilityInputs(store,key(0x800)),std::invalid_argument);
    }
}

TEST(OblivionBoundItems, InitialGrantWaitsForPlayerPlacementAndPublishesOnceOnRetry)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        LiveBoundFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        auto* cell = world.getPlayerPtr().getCell();
        ASSERT_NE(cell, nullptr);
        world.getPlayer().setCell(nullptr);
        const auto before = MWWorld::Game::captureInventory(world, f.mActor);
        EXPECT_NO_THROW(MWWorld::Game::activateActor(world, f.mActor));
        EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), before);
        world.getPlayer().setCell(cell);
        MWWorld::Game::updateBoundEquipment(world, f.mActor);
        const auto granted = MWWorld::Game::captureInventory(world, f.mActor);
        ASSERT_EQ(granted.size(), 3u);
        const auto saved = MWWorld::Game::captureRuntimeState(world);
        ASSERT_EQ(saved.mNativeBoundAbilities.at(f.mActor.getCellRef().getFormKey()).size(), 1u);
        EXPECT_NO_THROW(saved.serializeBinary());
        MWWorld::Game::updateBoundEquipment(world, f.mActor);
        EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), granted);
        EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities, saved.mNativeBoundAbilities);
    }
}

TEST(OblivionBoundItems, LiveGrantPublishesOwnershipInventoryCacheAndEquipmentObserverTogether)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        LiveBoundFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        // An ordinary item with the same base must remain separate from the
        // effect's new instance, including its original fractional condition.
        ASSERT_EQ(MWWorld::Game::addNativeInventoryItem(world, f.mActor, key(0xe10), 1), 1);
        ASSERT_TRUE(MWWorld::Game::equipActorItem(world, f.mActor, key(0xe10), true));
        auto& inventory = f.mActor.getClass().getInventoryStore(f.mActor);
        inventory.getSlot(MWWorld::InventoryStore::Slot_Cuirass)->getCellRef().setNativeItemCondition(121.5f);
        struct Observer : MWWorld::InventoryStoreListener
        {
            MWWorld::World& mWorld;
            MWWorld::Ptr mActor;
            unsigned mCalls = 0;
            Observer(MWWorld::World& world, MWWorld::Ptr actor) : mWorld(world), mActor(actor) {}
            void equipmentChanged() override
            {
                ++mCalls;
                const auto state = MWWorld::Game::captureRuntimeState(mWorld);
                EXPECT_EQ(state.mVersion, ESM4::CurrentRuntimeStateVersion);
                EXPECT_EQ(state.mNativeBoundAbilities.at(mActor.getCellRef().getFormKey()).size(), 1u);
                EXPECT_NO_THROW(state.serializeBinary());
                EXPECT_EQ(MWClass::OblivionNpc::getEquippedArmor(mActor).size(), 2u);
            }
        } observer(world, f.mActor);
        inventory.setInvListener(&observer);
        ASSERT_TRUE(MWWorld::Game::activateActor(world, f.mActor));
        EXPECT_EQ(observer.mCalls, 1u);
        auto saved = MWWorld::Game::captureRuntimeState(world);
        const auto roundtrip = ESM4::RuntimeState::deserializeBinary(saved.serializeBinary());
        EXPECT_EQ(roundtrip.mNativeBoundAbilities, saved.mNativeBoundAbilities);
        const auto& owned = saved.mNativeBoundAbilities.at(f.mActor.getCellRef().getFormKey());
        ASSERT_EQ(owned.size(), 1u);
        ASSERT_EQ(owned[0].mDisplacedEquipment.size(), 1u);
        EXPECT_EQ(owned[0].mDisplacedEquipment[0].mCondition, 121.5);
        const auto snapshot = MWWorld::Game::captureInventory(world, f.mActor);
        ASSERT_EQ(snapshot.size(), 4u);
        EXPECT_EQ(ESM4::inventoryCount(snapshot, key(0xe10)), 2);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            EXPECT_EQ(world.getWorldModel().getPtr(it->getCellRef().getRefNum()), *it);
            EXPECT_EQ(it->getContainerStore(), &inventory);
        }
        inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight)->getCellRef().setNativeItemCondition(4190.5f);
        const auto worn = MWWorld::Game::captureInventory(world, f.mActor);
        MWWorld::Game::updateBoundEquipment(world, f.mActor);
        EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), worn);
        EXPECT_EQ(observer.mCalls, 1u); // No repeat publication or repair.
        inventory.setInvListener(nullptr);
        const ESM::FormKeyResolver resolver(world.getContentFiles());
        EXPECT_NO_THROW(MWWorld::validateOblivionBoundEquipment(saved, world.getStore(), resolver));
        auto bad = saved;
        bad.mNativeBoundAbilities.begin()->second[0].mSpell = key(0xdead);
        EXPECT_THROW(MWWorld::validateOblivionBoundEquipment(bad, world.getStore(), resolver), std::invalid_argument);
        bad = saved;
        for (auto& ref : bad.mReferences)
            if (ref.mKey == f.mActor.getCellRef().getFormKey())
                for (auto& item : ref.mInventory)
                    if (item.mBoundSource) { item.mBase = key(0xe10); item.mBoundSource->mEffectIndex = 99; break; }
        EXPECT_THROW(MWWorld::validateOblivionBoundEquipment(bad, world.getStore(), resolver), std::invalid_argument);
    }
}

TEST(OblivionBoundItems, TerminalDeathRemovesGearButEssentialKnockoutRetainsIt)
{
    for (const bool essential : {false, true})
    {
        SCOPED_TRACE(essential);
        LiveBoundFixture f(false);
        auto& world = f.mFixture.mWorld;
        auto& combat = *MWMechanics::combatService(world);
        ASSERT_EQ(MWWorld::Game::addNativeInventoryItem(world, f.mActor, key(0xe10), 1), 1);
        ASSERT_TRUE(MWWorld::Game::equipActorItem(world, f.mActor, key(0xe10), true));
        MWWorld::Game::updateBoundEquipment(world, f.mActor);
        const auto before = MWWorld::Game::captureInventory(world, f.mActor);
        ASSERT_EQ(before.size(), 4u);
        ASSERT_TRUE(combat.killNonPlayer(f.mActor, ESM::FormKey::dynamic("player", 1), essential, {}));
        MWWorld::Game::advanceBoundEquipment(world, 0);
        const auto after = MWWorld::Game::captureInventory(world, f.mActor);
        if (essential)
        {
            EXPECT_EQ(after, before);
            EXPECT_FALSE(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities.empty());
        }
        else
        {
            ASSERT_EQ(after.size(), 1u);
            EXPECT_FALSE(after[0].mBoundSource);
            EXPECT_EQ(after[0].mBase, key(0xe10));
            EXPECT_EQ(after[0].mEquippedSlots, 0x3cu);
            EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities.empty());
            EXPECT_EQ(MWClass::OblivionNpc::getEquippedArmor(f.mActor).size(), 1u);
            MWWorld::Game::updateBoundEquipment(world, f.mActor);
            EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), after);
        }
    }
}

TEST(OblivionBoundItems, DeathCleanupIncludesDispositionActorsRegisteredAfterTheGrant)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        LiveBoundFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        MWWorld::Game::updateBoundEquipment(world, f.mActor);
        ASSERT_FALSE(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities.empty());

        // The prison dialogue changes a newly encountered NPC's disposition
        // after the assassins' bound gear has already been granted.
        auto npc = *store.search<ESM4::Npc>(key(0x800));
        npc.mId.mIndex = 0xe30;
        npc.mFormKey = key(0xe30);
        npc.mSpell.clear();
        store.getWritable<ESM4::Npc>().insertStatic(npc, key(0xe30));
        const auto* base = store.search<ESM4::Npc>(key(0xe30));
        ESM4::ActorCharacter placed{};
        placed.mId = {0xa02, base->mId.mContentFile};
        placed.mFormKey = key(0xa02);
        placed.mBaseObj = base->mId;
        placed.mBaseKey = key(0xe30);
        store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
        MWWorld::LiveCellRef<ESM4::Npc> live(placed, base);
        auto& cell = *f.mActor.getCell();
        const MWWorld::Ptr lateActor(cell.insert(&live), &cell);
        world.getWorldModel().registerPtr(lateActor);
        ASSERT_TRUE(MWWorld::Game::activateActor(world, lateActor));
        const auto lateKey = lateActor.getCellRef().getFormKey();
        ASSERT_TRUE(MWWorld::Game::modifyDisposition(world, lateKey, lateKey, 20));
        const auto before = MWWorld::Game::captureRuntimeState(world);
        EXPECT_NO_THROW(before.serializeBinary());
        ASSERT_TRUE(MWMechanics::combatService(world)->killNonPlayer(f.mActor, lateKey, false, {}));
        ASSERT_NO_THROW(MWWorld::Game::advanceBoundEquipment(world, 0));
        const auto after = MWWorld::Game::captureRuntimeState(world);
        EXPECT_TRUE(after.mNativeBoundAbilities.empty());
        EXPECT_EQ(after.mDispositionModifiers, before.mDispositionModifiers);
        EXPECT_FALSE(after.mPendingDeathEvents.empty());
        EXPECT_NO_THROW(after.serializeBinary());
        for (const auto& item : MWWorld::Game::captureInventory(world, f.mActor))
            EXPECT_FALSE(item.mBoundSource);
    }
}

TEST(OblivionBoundItems, SourceRemovalRestoresOrdinaryItemAndGenericRemovalRejectsBeforeMutation)
{
    LiveBoundFixture f(false);
    auto& world = f.mFixture.mWorld;
    ASSERT_EQ(MWWorld::Game::addNativeInventoryItem(world, f.mActor, key(0xe10), 1), 1);
    ASSERT_TRUE(MWWorld::Game::equipActorItem(world, f.mActor, key(0xe10), true));
    MWWorld::Game::updateBoundEquipment(world, f.mActor);
    const auto before = MWWorld::Game::captureInventory(world, f.mActor);
    EXPECT_THROW(MWWorld::Game::removeNativeInventoryItem(world, f.mActor, key(0xe12), 1), std::invalid_argument);
    EXPECT_EQ(MWWorld::Game::captureInventory(world, f.mActor), before);
    auto npc = *world.getStore().search<ESM4::Npc>(key(0x800));
    npc.mSpell.clear();
    world.getStore().getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
    MWWorld::Game::updateBoundEquipment(world, f.mActor);
    const auto after = MWWorld::Game::captureInventory(world, f.mActor);
    ASSERT_EQ(after.size(), 1u);
    EXPECT_EQ(after[0].mBase, key(0xe10));
    EXPECT_EQ(after[0].mEquippedSlots, 0x3cu);
    EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mNativeBoundAbilities.empty());
}

TEST(OblivionMeleeScripts, OnHitWithFiltersTheWeaponAndKeepsTheAttackingReference)
{
    MenuFixture f(ESM4::INFO_SayOnce, false,
        "scn ActivationReceiver\nshort calls\nBegin OnHitWith TestBlade\n"
        "if IsActionRef player\nset calls to calls + 1\nendif\nEnd\n");
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    ASSERT_EQ(world.getStore().findEsm4FormKey("TestBlade"), key(0xb21));
    const auto victim = f.mActor.getCellRef().getFormKey();
    scripts.dispatchWeaponHit(f.mActor, world.getPlayerPtr(), {});
    scripts.dispatchWeaponHit(f.mActor, world.getPlayerPtr(), key(0xb22));
    scripts.dispatchWeaponHit(f.mActor, f.mActor, key(0xb21));
    EXPECT_EQ(scripts.scriptVariable(victim, 1), 0);
    scripts.dispatchWeaponHit(f.mActor, world.getPlayerPtr(), key(0xb21));
    EXPECT_EQ(scripts.scriptVariable(victim, 1), 1);
}

TEST(OblivionMeleeScripts, AcquiredHitPublishesDamageBeforeFilteredCallbackAndCannotReplayAfterRestore)
{
    for (const bool shifted : {false, true}) for (unsigned scenario = 0; scenario < 11; ++scenario)
    {
        SCOPED_TRACE(shifted);
        SCOPED_TRACE(scenario);
        const bool miss = scenario == 2 || scenario == 6;
        const bool hostile = scenario == 3 || scenario == 5 || scenario == 6;
        const bool killInScript = scenario == 5;
        const bool playerHit = scenario >= 7;
        const bool idleDefender = scenario == 8 || scenario == 10;
        const bool stopInScript = scenario == 9 || scenario == 10;
        const bool matching = scenario != 1;
        const std::string script = "scn ActivationReceiver\nshort calls\nBegin OnHit "
            + std::string(playerHit || !matching ? "player" : "HitSourceRef")
            + "\nif GetAV Health < 100\nset calls to calls + 1\nsetstage MenuQuest 20\n"
            + (killInScript ? "kill\n" : "") + (stopInScript ? "stopcombat\n" : "") + "endif\nEnd\n";
        MenuFixture f(ESM4::INFO_SayOnce, shifted, script);
        auto& fixture = f.mFixture;
        auto& world = fixture.mWorld;
        auto& store = world.getStore();
        auto& combat = *MWMechanics::combatService(world);
        auto& scripts = *MWWorld::scriptHost(world);
        const auto* base = f.mActor.get<ESM4::Npc>()->mBase;
        auto& cell = world.getWorldModel().getCell(ESM::RefId(ESM::FormId{0xb20, base->mId.mContentFile}));
        MWWorld::Ptr attacker = cell.getPtr(ESM::RefId(base->mId));
        ASSERT_FALSE(attacker.isEmpty());
        f.mActor = f.mActor.getCell()->moveTo(f.mActor, &cell);
        world.getWorldModel().registerPtr(f.mActor);
        world.getPlayer().setCell(&cell);
        world.getWorldModel().registerPtr(attacker);
        ASSERT_EQ(store.findEsm4FormKey("HitSourceRef"), key(0xa01));
        ASSERT_TRUE(MWWorld::Game::activateActor(world, attacker));
        attacker.getClass().getCreatureStats(attacker).setDrawState(MWMechanics::DrawState::Weapon);
        if (scenario >= 3)
        {
            // StartCombat captures actual World state before creating the first
            // controller, so this fixture also needs a real Player profile.
            ESM4::Class cls{};
            cls.mId = {0xb30, base->mId.mContentFile};
            cls.mData.mFavoredAttributes = {0, 1};
            for (std::size_t i = 0; i < 7; ++i) cls.mData.mMajorSkills[i] = 12 + i;
            store.getWritable<ESM4::Class>().insertStatic(cls, key(0xb30));
            ESM::Race sharedRace; sharedRace.blank();
            sharedRace.mId = ESM::RefId(ESM::FormId{0x810, base->mId.mContentFile});
            store.getWritable<ESM::Race>().insertStatic(sharedRace);
            ESM::Class sharedClass; sharedClass.blank(); sharedClass.mId = ESM::RefId(cls.mId);
            store.getWritable<ESM::Class>().insertStatic(sharedClass);
            auto playerBase = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
            playerBase.mRace = sharedRace.mId; playerBase.mClass = sharedClass.mId;
            auto prepared = store.preparePlayerRecord(playerBase);
            world.getPlayer().set(prepared.commit());
            world.getPlayer().setCell(&cell);
        }

        const auto npcSource = attacker;
        if (playerHit)
        {
            // A committed Player punch now consults its winning native SKIL.
            ESM4::Skill hand{};
            hand.mId = {0xb31, base->mId.mContentFile}; hand.mIndex = 17;
            hand.mData = ESM4::SkillData{17, 0, 0, {.6f, 1.f}};
            store.getWritable<ESM4::Skill>().insertStatic(hand, key(0xb31));
            auto playerSource = *base;
            playerSource.mId = {7,base->mId.mContentFile + 1};
            playerSource.mFormKey = ESM::FormKey::content("Oblivion.esm",7);
            store.getWritable<ESM4::Npc>().insertStatic(playerSource,playerSource.mFormKey);
            ASSERT_TRUE(MWWorld::Game::initializePlayerActor(world));
            attacker = world.getPlayerPtr();
            attacker.getRefData().setPosition(npcSource.getRefData().getPosition());
            attacker.getClass().getCreatureStats(attacker).setDrawState(MWMechanics::DrawState::Weapon);
        }

        if (scenario == 7)
        {
            ESM4::CombatStyle style{};
            style.mId = {0xd70,base->mId.mContentFile};
            style.mStandard.emplace();
            style.mStandard->mAttackChance = 100;
            style.mStandard->mFlags = 34;
            style.mStandard->mDoNotAcquire = true;
            store.getWritable<ESM4::CombatStyle>().insertStatic(style,key(0xd70));
            auto npc = *store.search<ESM4::Npc>(key(0x800));
            npc.mCombatStyle = style.mId;
            store.getWritable<ESM4::Npc>().insertStatic(npc,key(0x800));
        }

        // A real public Physics/VFS admission supplies the contact bodies.
        // There is no renderer or mocked contact-acquisition result.
        osg::ref_ptr<osg::Geode> model = new osg::Geode;
        osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry;
        osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array;
        for (const float z : {0.f, 128.f})
            for (const auto xy : {osg::Vec2f(-16,-16), osg::Vec2f(16,-16), osg::Vec2f(16,16), osg::Vec2f(-16,16)})
                vertices->push_back(osg::Vec3f(xy.x(), xy.y(), z));
        geometry->setVertexArray(vertices);
        osg::ref_ptr<osg::DrawElementsUInt> triangles = new osg::DrawElementsUInt(GL_TRIANGLES);
        for (const unsigned index : {0u,2u,1u,0u,3u,2u,4u,5u,6u,4u,6u,7u,
                 0u,1u,5u,0u,5u,4u,1u,2u,6u,1u,6u,5u,2u,3u,7u,2u,7u,6u,3u,0u,4u,3u,4u,7u})
            triangles->push_back(index);
        geometry->addPrimitiveSet(triangles);
        model->addDrawable(geometry);
        ASSERT_TRUE(osgDB::writeNodeFile(*model, (fixture.mDirectory / "hit-actor.osgt").string()));
        fixture.mVfs.addArchive(std::make_unique<VFS::FileSystemArchive>(fixture.mDirectory));
        fixture.mVfs.buildIndex();
        auto* scene = fixture.mResources.getSceneManager();
        scene->setShaderPath(std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR) / "files/shaders");
        auto defines = Shader::getDefaultDefines();
        for (const auto& [name, value] : SceneUtil::ShadowManager::getShadowsDisabledDefines())
            defines[name] = value;
        osg::ref_ptr<SceneUtil::LightManager> lights
            = new SceneUtil::LightManager(SceneUtil::LightSettings{}, &fixture.mResources);
        for (const auto& [name, value] : lights->getLightDefines()) defines[name] = value;
        scene->getShaderManager().setGlobalDefines(defines);
        auto& physics = world.initializePhysics(new osg::Group);
        for (const auto& ptr : {attacker, f.mActor})
        {
            ptr.getRefData().setBaseNode(new SceneUtil::PositionAttitudeTransform);
            physics.addActor(ptr, VFS::Path::Normalized("hit-actor.osgt"));
        }
        const auto actor = playerHit ? ESM::FormKey::dynamic("player",1) : attacker.getCellRef().getFormKey();
        const auto victim = f.mActor.getCellRef().getFormKey();
        if (scenario >= 3)
        {
            const std::array residents{npcSource, f.mActor};
            combat.setNonPlayerBaseValue(f.mActor, 34, 100, residents);
            if (playerHit)
            {
                if (!idleDefender) { ASSERT_TRUE(MWWorld::Game::executeStartCombat(world, f.mActor,npcSource)); }
            }
            else if (hostile) ASSERT_TRUE(MWWorld::Game::executeStartCombat(world, attacker, f.mActor));
            else combat.engage(actor, victim); // An undirected graph edge is insufficient.
        }
        if (miss) f.mActor.getRefData().disable();
        const auto strike = combat.beginMeleeStrike(actor, ESM4::MeleeStrikeKind::Left, "handtohandattackleft");
        ASSERT_TRUE(combat.bindMeleePlayback(strike, actor));
        ASSERT_TRUE(combat.advanceOrdinaryMeleePhase(strike, actor, 0, .3f, {0,.2f,.6f,1}));
        const float before = combat.getNonPlayerValue(f.mActor, 8);
        const int stageBefore = f.stage();
        ASSERT_EQ(before, 100);
        auto result = MWMechanics::commitOblivionMeleeContact(world, strike, attacker, f.mActor, 200, 0, 0, false);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->mVictim.isEmpty(), miss);
        const float after = combat.getNonPlayerValue(f.mActor, 8);
        if (miss) EXPECT_EQ(after, before);
        else EXPECT_LT(after, before);
        const int expected = matching && !miss ? 1 : 0;
        EXPECT_EQ(scripts.scriptVariable(victim, 1), expected);
        EXPECT_EQ(f.stage(), expected ? 20 : stageBefore);
        const bool responds = (hostile && !miss && !killInScript) || (playerHit && !stopInScript);
        EXPECT_EQ(MWWorld::Game::isCombatTarget(world, victim, actor).value_or(false), responds);
        if (responds) { EXPECT_EQ(MWWorld::Game::getCombatTarget(world, victim), actor); }
        if (killInScript) { EXPECT_EQ(combat.findActorLife(victim)->mPhase, ESM4::ActorLifePhase::Dead); }
        if (scenario == 7)
        {
            // The defender's directed target survives the other actor's
            // StopCombat, while the symmetric service edge is deliberately
            // removed. Its next actual AI update must repair bookkeeping.
            ASSERT_TRUE(MWMechanics::updateOblivionMeleeAi(world,f.mActor,true,.05f));
            ASSERT_TRUE(combat.findMeleeState(victim)->mAiIntent);
            ASSERT_TRUE(combat.stopCombat(actor));
            ASSERT_FALSE(combat.isInCombatWith(victim,actor));
            ASSERT_EQ(MWWorld::Game::getCombatTarget(world, victim),actor);
            ASSERT_TRUE(MWMechanics::updateOblivionMeleeAi(world,f.mActor,true,.05f));
            EXPECT_TRUE(combat.isInCombatWith(victim,actor));
            ASSERT_TRUE(combat.findMeleeState(victim)->mAiIntent);
            EXPECT_EQ(combat.findMeleeState(victim)->mAiIntent->mTarget,actor);
        }
        const auto afterResponseRandom = combat.combatRandomState();
        EXPECT_FALSE(MWMechanics::commitOblivionMeleeContact(world, strike, attacker, f.mActor, 200, 0, 0, false));
        EXPECT_EQ(scripts.scriptVariable(victim, 1), expected);
        EXPECT_EQ(combat.combatRandomState(), afterResponseRandom);
        EXPECT_EQ(MWWorld::Game::isCombatTarget(world, victim, actor).value_or(false), responds);

        ESM4::RuntimeState saved;
        saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        saved.mPlayer.mCell = key(0xb20);
        saved.mPlayer.mRace = key(0x810);
        saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class", 1);
        for (const auto& ptr : {npcSource, f.mActor})
        {
            ESM4::RuntimeReferenceState reference;
            reference.mKey = ptr.getCellRef().getFormKey();
            reference.mBase = key(0x800);
            reference.mCell = key(0xb20);
            reference.mPosition = ptr.getRefData().getPosition();
            reference.mEnabled = ptr.getRefData().isEnabled();
            saved.mReferences.push_back(reference);
        }
        combat.capture(saved);
        scripts.capture(saved);
        const auto restored = ESM4::RuntimeState::deserializeBinary(saved.serializeBinary());
        combat.restore(restored, store);
        scripts.restore(restored);
        EXPECT_FALSE(MWMechanics::commitOblivionMeleeContact(world, strike, attacker, f.mActor, 200, 0, 0, false));
        EXPECT_EQ(combat.getNonPlayerValue(f.mActor, 8), after);
        EXPECT_EQ(scripts.scriptVariable(victim, 1), expected);
    }
}

TEST(OblivionTutorialAction, NativeResurrectionRestoresBaseInventoryAndPreservesPositionAndDeathHistory)
{
    for (const bool shifted : {false, true})
    {
        const auto gold = record(ESM4::REC_MISC, 0xf,
            sub(ESM::fourCC("EDID"), std::string("Gold001\0", 8))
            + sub(ESM::fourCC("DATA"), bytes(1u) + bytes(0.f)));
        SwitchFixture f(shifted, false, gold, 1, false);
        auto& world = f.mFixture.mWorld;
        auto& combat = *MWMechanics::combatService(world);
        auto& scripts = *MWWorld::scriptHost(world);
        auto& store = world.getStore();
        MWClass::Miscellaneous::registerSelf();
        auto npc = *store.search<ESM4::Npc>(key(0x800));
        const auto goldId = ESM::FormId{0xf, npc.mId.mContentFile}.toUint32();
        npc.mInventory = {{goldId, 3}};
        store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
        auto& target = f.mActor.getClass().getInventoryStore(f.mActor);
        MWWorld::ManualRef goldStack(store, MWWorld::ContainerStore::sGoldId, 17);
        target.clear();
        target.add(goldStack.getPtr(), 17, false);
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        scripts.call("SetEssential", {}, {ObScript::ReferenceValue{key(0x800), {}}, std::int64_t(0)}, context, {});
        const auto health = combat.getNonPlayerValue(f.mActor, 8);
        auto position = f.mActor.getRefData().getPosition();
        position.pos[0] = 1100;
        f.mActor.getRefData().setPosition(position);
        const auto count = [&] { return target.count(MWWorld::ContainerStore::sGoldId); };
        ASSERT_EQ(count(), 17);
        for (const bool preserve : {false, true})
        {
            ASSERT_TRUE(combat.setProcessAlerted(context.mSelf, true));
            ASSERT_TRUE(MWWorld::Game::killActor(world, f.mActor, ESM::FormKey::dynamic("player", 1)));
            const auto deaths = combat.getDeadCount(key(0x800));
            const auto queued = MWWorld::Game::captureRuntimeState(world).mPendingDeathEvents;
            ASSERT_TRUE(f.mActor.getClass().getCreatureStats(f.mActor).isDead());
            // A later unresolved base item must reject before publishing any reset.
            npc.mInventory.push_back({ESM::FormId{0xdead, npc.mId.mContentFile}.toUint32(), 1});
            store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            EXPECT_THROW(scripts.call("Resurrect", {}, {}, context, {}), ObScript::RuntimeError);
            EXPECT_TRUE(f.mActor.getClass().getCreatureStats(f.mActor).isDead());
            EXPECT_EQ(combat.getDeadCount(key(0x800)), deaths);
            EXPECT_EQ(count(), preserve ? 3 : 17);
            npc.mInventory.pop_back();
            store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
            // With no attached body, argument1 follows the original full-reset fallback.
            ASSERT_NO_THROW(scripts.call("Resurrect", {}, {std::int64_t(preserve)}, context, {}));
            EXPECT_FALSE(f.mActor.getClass().getCreatureStats(f.mActor).isDead());
            EXPECT_EQ(combat.getNonPlayerValue(f.mActor, 8), health);
            EXPECT_EQ(count(), 3);
            EXPECT_EQ(f.mActor.getRefData().getPosition().pos[0], 1100);
            EXPECT_EQ(combat.getDeadCount(key(0x800)), deaths);
            EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).mPendingDeathEvents, queued);
            EXPECT_EQ(combat.findActorValues(context.mSelf)->mProcess, ESM4::ActorValueProcess::Low);
            EXPECT_FALSE(combat.getProcessAlerted(context.mSelf));
            EXPECT_FALSE(combat.findMeleeState(context.mSelf));
            EXPECT_FALSE(combat.actorRagdoll(context.mSelf));
        }
    }
}

TEST(OblivionEssential, ScriptBaseFlagAppliesToCachedAndNewReferencesAndSurvivesRestore)
{
    for (const bool shifted : {false, true})
    {
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        auto& combat = *MWMechanics::combatService(world);
        auto* scripts = MWWorld::scriptHost(world);
        auto& store = world.getStore();
        ObScript::RuntimeContext context;
        context.mSelf = f.mActor.getCellRef().getFormKey();
        const auto base = key(0x800);
        const bool original = f.mActor.getClass().isEssential(f.mActor); // Cache before changing flag.
        const auto set = [&](bool essential) {
            const std::vector<ObScript::Value> args{ObScript::ReferenceValue{base, {}}, std::int64_t(essential)};
            scripts->call("SetEssential", {}, args, context, {});
        };
        for (const auto raw : {std::numeric_limits<std::int32_t>::min(), -1, 0, 1, 2,
                 std::numeric_limits<std::int32_t>::max()})
        {
            const std::vector<ObScript::Value> args{ObScript::ReferenceValue{base, {}}, std::int64_t(raw)};
            scripts->call("SetEssential", {}, args, context, {});
            EXPECT_EQ(f.mActor.getClass().isEssential(f.mActor), raw > 0);
        }
        set(!original);
        EXPECT_EQ(f.mActor.getClass().isEssential(f.mActor), !original);
        EXPECT_EQ(MWWorld::Game::getEssentialOverride(world, base), !original);
        EXPECT_EQ(combat.getBaseEssential(base), !original);
        EXPECT_FALSE(MWWorld::Game::setEssential(world, context.mSelf, true)); // Base scope, never reference alias.
        EXPECT_FALSE(MWWorld::Game::setEssential(world, key(0xdead), true));
        const auto* npc = store.search<ESM4::Npc>(base);
        EXPECT_EQ((npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Essential) != 0, original);
        ESM4::ActorCharacter placed{};
        placed.mId = {0xa02, npc->mId.mContentFile}; placed.mFormKey = key(0xa02);
        placed.mBaseObj = npc->mId; placed.mBaseKey = base;
        store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
        MWWorld::LiveCellRef<ESM4::Npc> live(placed, npc);
        auto& cell = *f.mActor.getCell();
        const MWWorld::Ptr next(cell.insert(&live), &cell);
        world.getWorldModel().registerPtr(next);
        EXPECT_EQ(next.getClass().isEssential(next), !original);
        const auto snapshot = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        ASSERT_EQ(snapshot.mNativeActorBases.size(), 1u);
        EXPECT_EQ(snapshot.mNativeActorBases.front().mEssential, !original);
        EXPECT_TRUE(snapshot.mNativeActorBases.front().mValues.empty());
        EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world, snapshot));
        set(original);
        EXPECT_EQ(next.getClass().isEssential(next), original);
        combat.restore(snapshot, store);
        EXPECT_EQ(f.mActor.getClass().isEssential(f.mActor), !original);
        EXPECT_EQ(next.getClass().isEssential(next), !original);
        auto legacy = snapshot;
        legacy.mNativeActorBases.clear(); legacy.mVersion = 83;
        combat.restore(legacy, store);
        EXPECT_EQ(f.mActor.getClass().isEssential(f.mActor), original);
        set(false);
        ASSERT_TRUE(MWWorld::Game::killActor(world, f.mActor, {}));
        ASSERT_NE(combat.findActorLife(context.mSelf), nullptr);
        EXPECT_EQ(combat.findActorLife(context.mSelf)->mPhase, ESM4::ActorLifePhase::Dead);
    }
}

TEST(OblivionQuestStages, NestedPrerequisitesCannotLowerStageOrReplayUnrepeatableResultsAfterRestore)
{
    for (const bool shifted : {false, true}) for (const bool repeat : {false, true})
    {
        const auto stage = [&](std::uint16_t number, const std::string& source) {
            return sub(ESM::fourCC("INDX"), bytes(number))
                + sub(ESM::fourCC("QSDT"), std::string(1, '\0'))
                + sub(ESM::fourCC("SCTX"), source);
        };
        const auto quest = record(ESM4::REC_QUST, 0xd10,
            sub(ESM::fourCC("EDID"), std::string("StageFlow\0", 10))
            + sub(ESM::fourCC("DATA"), std::string{char(repeat ? ESM4::Quest::Flag_AllowRepeatStages : 0), char(50)})
            + stage(10, "getstage StageFlow\n")
            + stage(20, "setstage StageFlow 10\n")
            + stage(30, "setstage StageFlow 20\n"));
        SwitchFixture f(shifted, false, quest, 1);
        auto& world = f.mFixture.mWorld;
        auto* scripts = MWWorld::scriptHost(world);
        ObScript::RuntimeContext context;
        const auto set = [&](int value) {
            const std::vector<ObScript::Value> args{ObScript::ReferenceValue{key(0xd10), {}}, std::int64_t(value)};
            scripts->call("SetStage", {}, args, context, {});
        };
        const auto query = [&] {
            const std::vector<ObScript::Value> args{ObScript::ReferenceValue{key(0xd10), {}}};
            return ObScript::asInteger(scripts->call("GetStage", {}, args, context, {}));
        };
        const auto sequence = [&] { ESM4::RuntimeState state; scripts->capture(state); return state.mScriptEventSequence; };
        const auto before = sequence();
        set(30);
        EXPECT_EQ(query(), 30);
        EXPECT_EQ(sequence() - before, 3u);
        auto saved = MWWorld::Game::captureRuntimeState(world);
        const auto row = std::ranges::find(saved.mQuests, key(0xd10), &ESM4::RuntimeQuestState::mQuest);
        ASSERT_NE(row, saved.mQuests.end());
        EXPECT_EQ(row->mCompletedStages, (std::vector<std::int32_t>{10,20,30}));
        set(30);
        EXPECT_EQ(query(), 30);
        EXPECT_EQ(sequence() - before, repeat ? 6u : 3u);
        scripts->restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        EXPECT_EQ(query(), 30);
        set(20);
        EXPECT_EQ(query(), 30);
        EXPECT_EQ(sequence() - before, repeat ? 5u : 3u);
    }
}

TEST(OblivionQuestStages, ResultScriptsUseTheirOwningEntryConditionsBeforeNestedStageChanges)
{
    const auto entry = [](std::string result, int prerequisite = -1, bool done = false) {
        auto data = sub(ESM::fourCC("QSDT"), std::string(1, '\0'));
        if (prerequisite >= 0)
        {
            ESM4::AIPackage::CTDA condition{};
            condition.fnIndex = 59; // GetStageDone
            condition.param1 = 0xd10;
            condition.param2 = prerequisite;
            condition.compValue = done ? 1.f : 0.f;
            data += sub(ESM::fourCC("CTDA"), bytes(condition));
        }
        return data + sub(ESM::fourCC("SCTX"), result);
    };
    const auto quest = record(ESM4::REC_QUST, 0xd10,
        sub(ESM::fourCC("EDID"), std::string("StageFlow\0", 10))
        + sub(ESM::fourCC("DATA"), std::string{char(0), char(50)})
        + sub(ESM::fourCC("INDX"), bytes(std::uint16_t(40)))
        + entry("setstage StageFlow 10\n")
        + entry("setstage StageFlow 20\n", 10, true)
        + entry("setstage StageFlow 30\n", 10, false));
    SwitchFixture f(false, false, quest, 1);
    auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
    ObScript::RuntimeContext context;
    const std::vector<ObScript::Value> args{ObScript::ReferenceValue{key(0xd10), {}}, std::int64_t(40)};
    scripts->call("SetStage", {}, args, context, {});
    const auto* state = scripts->findQuestState(key(0xd10));
    ASSERT_NE(state, nullptr);
    EXPECT_EQ(state->mCompletedStages, (std::vector<std::int32_t>{10, 30, 40}));
    EXPECT_TRUE(state->mJournal.empty());
}

namespace
{
    std::string conversationRecords(unsigned nextSpeaker = 0, bool cycle = false, bool self = false)
    {
        const auto info = [&](unsigned id, unsigned speaker, unsigned listener,
                              unsigned next, unsigned flags, int stage,
                              const std::vector<unsigned>& links, int result) {
            auto data = sub(ESM::fourCC("DATA"), std::string{char(1), char(next), char(flags)})
                + sub(ESM::fourCC("QSTI"), bytes(0xd10u));
            ESM4::TargetResponseData text{};
            text.responseNo = 1;
            data += sub(ESM::fourCC("TRDT"), bytes(text).substr(0,16))
                + sub(ESM::fourCC("NAM1"), std::string("Conversation response\0",22));
            for (auto [target, base] : {std::pair{false, speaker}, std::pair{true, listener}})
            {
                ESM4::AIPackage::CTDA condition{};
                condition.condition = target ? 2 : 0;
                condition.fnIndex = 72;
                condition.param1 = base;
                condition.compValue = 1.f;
                data += sub(ESM::fourCC("CTDA"), bytes(condition));
            }
            if (stage >= 0)
            {
                ESM4::AIPackage::CTDA condition{};
                condition.fnIndex = 58;
                condition.param1 = 0xd10;
                condition.compValue = stage;
                data += sub(ESM::fourCC("CTDA"), bytes(condition));
            }
            for (unsigned link : links) data += sub(ESM::fourCC("TCLT"), bytes(link));
            data += sub(ESM::fourCC("SCTX"), "setstage ConversationFlow " + std::to_string(result) + "\n");
            return record(ESM4::REC_INFO, id, data);
        };
        const unsigned listener = self ? 0x800 : 0xd11;
        const unsigned other = nextSpeaker == 1 ? 0x800 : listener;
        const unsigned target = nextSpeaker == 1 ? listener : 0x800;
        const unsigned once = cycle ? 0 : ESM4::INFO_SayOnce;
        // Same-speaker speeches advance their quest variable immediately to
        // unlock the next line, as in Burd's briefing at the Bruma Gate.
        const unsigned openingFlags = nextSpeaker == 1 ? once | ESM4::INFO_RunImmediately : once;
        return record(ESM4::REC_QUST, 0xd10,
                   sub(ESM::fourCC("EDID"), std::string("ConversationFlow\0",17))
                   + sub(ESM::fourCC("DATA"), std::string{char(1),char(50)}))
            + topic(0xd20,"HELLO","Hello")
            + group(0xd20, info(0xd21,0x800,listener,nextSpeaker,openingFlags,cycle ? -1 : 0,{0xd30,0xd40},10))
            + topic(0xd30,"IneligibleConversation","Ineligible")
            + group(0xd30, info(0xd31,other,target,0,once,99,{},99))
            + topic(0xd40,"ConversationReply","Reply")
            + group(0xd40, info(0xd41,other,target,0,once,cycle ? -1 : 10,{0xd50},20))
            + topic(0xd50,"GOODBYE","Goodbye")
            + group(0xd50, info(0xd51,target,other,cycle ? 1 : 0,cycle ? 0 : ESM4::INFO_Goodbye | once,
                  cycle ? -1 : 20,{0xd20},30));
    }

    MWWorld::Ptr conversationPartner(SwitchFixture& f)
    {
        auto& world = f.mFixture.mWorld;
        auto npc = *f.mActor.get<ESM4::Npc>()->mBase;
        npc.mId.mIndex = 0xd11;
        npc.mFormKey = key(0xd11);
        world.getStore().getWritable<ESM4::Npc>().insertStatic(npc,npc.mFormKey);
        const auto* base = world.getStore().search<ESM4::Npc>(key(0xd11));
        ESM4::ActorCharacter placed{};
        placed.mId = {0xa02,base->mId.mContentFile};
        placed.mFormKey = key(0xa02);
        placed.mBaseObj = base->mId;
        placed.mBaseKey = key(0xd11);
        world.getStore().getWritable<ESM4::ActorCharacter>().insertStatic(placed,placed.mFormKey);
        MWWorld::LiveCellRef<ESM4::Npc> live(placed,base);
        auto& cell = *f.mActor.getCell();
        auto result = MWWorld::Ptr(cell.insert(&live),&cell);
        world.getWorldModel().registerPtr(result);
        if (!MWWorld::Game::activateActor(world, result)) throw std::runtime_error("cannot activate conversation listener");
        return result;
    }
}

TEST(OblivionConversation, LinkedNpcResponsesUseSpeakerTargetConditionsResultsAndPersistedHistory)
{
    for (const bool shifted : {false,true}) for (unsigned nextSpeaker : {0u,1u,2u})
    {
        SCOPED_TRACE(shifted);
        SCOPED_TRACE(nextSpeaker);
        SwitchFixture f(shifted,false,conversationRecords(nextSpeaker),9);
        const auto listener = conversationPartner(f);
        auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
        ObScript::RuntimeContext context;
        context.mSelf = key(0xa00);
        const auto start = [&](const ESM::FormKey& target) {
            const std::vector<ObScript::Value> args{ObScript::ReferenceValue{target,{}}};
            return ObScript::asInteger(scripts->call("StartConversation",{},args,context,{}));
        };
        EXPECT_EQ(start(key(0xa00)),0); // Self is not a conversation partner.
        EXPECT_EQ(start(listener.getCellRef().getFormKey()),3);
        auto saved = MWWorld::Game::captureRuntimeState(f.mFixture.mWorld);
        const auto quest = std::ranges::find(saved.mQuests,key(0xd10),&ESM4::RuntimeQuestState::mQuest);
        ASSERT_NE(quest,saved.mQuests.end());
        EXPECT_EQ(quest->mStage,30);
        for (unsigned id : {0xd21u,0xd41u,0xd51u}) EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(id)));
        EXPECT_FALSE(scripts->hasSpokenDialogueInfo(key(0xd31)));
        const auto sequence = saved.mScriptEventSequence;
        scripts->restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        EXPECT_EQ(start(listener.getCellRef().getFormKey()),0);
        scripts->capture(saved);
        EXPECT_EQ(saved.mScriptEventSequence,sequence);
    }
}

TEST(OblivionConversation, LinkedCycleStopsWithoutReplayingAResponse)
{
    SwitchFixture f(false,false,conversationRecords(0,true),9);
    const auto listener = conversationPartner(f);
    auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
    ObScript::RuntimeContext context;
    context.mSelf = key(0xa00);
    const std::vector<ObScript::Value> args{ObScript::ReferenceValue{listener.getCellRef().getFormKey(),{}}};
    EXPECT_EQ(ObScript::asInteger(scripts->call("StartConversation",{},args,context,{})),3);
}

TEST(OblivionConversation, ExplicitTopicRunsLinkedSpeechWithTheSpeakerAsListener)
{
    SwitchFixture f(false, false, conversationRecords(1, false, true), 9);
    auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
    ObScript::RuntimeContext context;
    context.mSelf = key(0xa00);
    const ObScript::ReferenceValue speaker{context.mSelf, {}};
    const std::vector<ObScript::Value> defaultArgs{speaker};
    EXPECT_EQ(ObScript::asInteger(scripts->call("StartConversation", {}, defaultArgs, context, {})), 0);

    const std::vector<ObScript::Value> speechArgs{speaker, ObScript::ReferenceValue{key(0xd20), {}}};
    EXPECT_EQ(ObScript::asInteger(scripts->call("StartConversation", {}, speechArgs, context, {})), 3);
    const auto* quest = scripts->findQuestState(key(0xd10));
    ASSERT_NE(quest, nullptr);
    EXPECT_EQ(quest->mCompletedStages, (std::vector<std::int32_t>{10, 20, 30}));
    for (unsigned id : {0xd21u, 0xd41u, 0xd51u})
        EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(id)));
}

TEST(OblivionConversation, IsTalkingQueriesIndividualSpeaker)
{
    SwitchFixture f(false, false, conversationRecords(0), 9);
    const auto listener = conversationPartner(f);
    struct SpeechSoundManager : MWSound::SoundManager
    {
        using MWSound::SoundManager::SoundManager;
        MWWorld::ConstPtr mSpeaker;

        bool sayActive(const MWWorld::ConstPtr& actor) const override
        {
            return actor == mSpeaker;
        }
    } sound(&f.mFixture.mVfs, false);
    f.mFixture.mEnvironment.setSoundManager(sound);
    auto* scripts = MWWorld::scriptHost(f.mFixture.mWorld);
    ObScript::RuntimeContext context;
    context.mSelf = f.mActor.getCellRef().getFormKey();
    const ObScript::ReferenceValue other{listener.getCellRef().getFormKey(), {}};
    const auto query = [&](const std::optional<ObScript::Value>& target = {}) {
        return ObScript::asInteger(scripts->call("IsTalking", target, {}, context, {}));
    };

    EXPECT_EQ(query(), 0);
    sound.mSpeaker = f.mActor;
    EXPECT_EQ(query(), 1);
    EXPECT_EQ(query(other), 0);
    sound.mSpeaker = listener;
    EXPECT_EQ(query(), 0);
    EXPECT_EQ(query(other), 1);
    EXPECT_EQ(query(ObScript::ReferenceValue{key(0xeeee), {}}), 0);

    f.mFixture.mEnvironment.setSoundManager(*f.mFixture.mSoundManager);
}

TEST(OblivionConversation, FindNpcActionWaitsForResidentLineOfSightAcrossRestore)
{
    for (bool shifted : {false,true})
    {
        const auto find = record(ESM4::REC_PACK,0xd60,
            sub(ESM::fourCC("EDID"),std::string("FindConversationPartner\0",24))
            + sub(ESM::fourCC("PKDT"),bytes(0u) + std::string{char(0),char(0xff),char(0),char(20)})
            + sub(ESM::fourCC("PSDT"),std::string{char(0xff),char(0xff),char(0),char(0xff)} + bytes(0u))
            + sub(ESM::fourCC("PTDT"),bytes(0u) + bytes(0xa02u) + bytes(200u)));
        SwitchFixture f(shifted,false,conversationRecords() + find,10);
        const auto listener = conversationPartner(f);
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd60)));
        auto saved = f.capture();
        auto actor = std::ranges::find(saved.mActorAi,key(0xa00),&ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor,saved.mActorAi.end());
        actor->mPhase = ESM4::PackagePhase::Act;
        actor->mTarget = listener.getCellRef().getFormKey();
        actor->mTier = ESM4::ProcessTier::Low;
        ai.restore(saved);
        ai.update(f.mActor,.05f,false);
        ai.commitPendingTransitions(); // Low process cannot start speech.
        saved = f.capture();
        actor = std::ranges::find(saved.mActorAi,key(0xa00),&ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor,saved.mActorAi.end());
        EXPECT_EQ(actor->mPhase,ESM4::PackagePhase::Act);
        actor->mTier = ESM4::ProcessTier::High;
        ai.restore(saved);
        ai.commitPendingTransitions(); // Headless actors have no resident LOS.
        auto after = f.capture();
        actor = std::ranges::find(after.mActorAi,key(0xa00),&ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor,after.mActorAi.end());
        EXPECT_EQ(actor->mPhase,ESM4::PackagePhase::Act);
        EXPECT_EQ(actor->mPackage,key(0xd60));
        EXPECT_FALSE(MWWorld::scriptHost(f.mFixture.mWorld)->hasSpokenDialogueInfo(key(0xd21)));
        ai.restore(after);
        ai.commitPendingTransitions();
        after = f.capture();
        actor = std::ranges::find(after.mActorAi,key(0xa00),&ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor,after.mActorAi.end());
        EXPECT_EQ(actor->mPhase,ESM4::PackagePhase::Act);
        EXPECT_TRUE(after.mPendingPackageDone.empty());
    }
}

TEST(OblivionConversation, ExpiredBaseVisitCompletesOffscreenAcrossRestore)
{
    const auto find = record(ESM4::REC_PACK, 0xd60,
        sub(ESM::fourCC("EDID"), std::string("FindConversationPartner\0", 24))
        + sub(ESM::fourCC("PKDT"), bytes(4u) + std::string{ char(0), char(0xff), char(0), char(20) })
        + sub(ESM::fourCC("PSDT"), std::string{ char(0xff), char(0xff), char(7), char(6) } + bytes(0u))
        + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0xa02u) + bytes(200u)));
    for (const bool unloaded : { false, true })
    {
        SCOPED_TRACE(unloaded);
        SwitchFixture f(unloaded, false, conversationRecords() + find, 10, false);
        const auto listener = conversationPartner(f);
        auto& world = f.mFixture.mWorld;
        auto& ai = *MWMechanics::packageService(world);
        const auto actor = f.mActor.getCellRef().getFormKey();
        const auto clock = world.getTimeManager()->getEpochTimeStamp();
        const ESM4::CalendarInstant now{ clock.mYear, clock.mMonth, clock.mDay, clock.mGameHour };
        auto saved = f.capture();
        const auto row = std::ranges::find(saved.mActorAi, actor, &ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(row, saved.mActorAi.end());
        row->mPackage = key(0xd60);
        row->mSource = ESM4::PackageSource::Base;
        row->mPackageType = ESM4::AIPackageType::Find;
        row->mProcedure = ESM4::packageProcedure(row->mPackageType);
        row->mPhase = ESM4::PackagePhase::Act;
        row->mTarget = listener.getCellRef().getFormKey();
        row->mTier = ESM4::ProcessTier::Low;
        row->mScheduleWindow = ESM4::ScheduleWindow{
            ESM4::calendarAddHours(now, -23), ESM4::calendarAddHours(now, 1), 24 };
        if (unloaded)
            world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        const auto step = [&] {
            ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
            if (unloaded)
                ai.updateUnloaded(.25f);
            else
                ai.update(f.mActor, .05f, false);
        };
        step();
        ASSERT_EQ(ai.state(actor)->mPhase, ESM4::PackagePhase::Act);
        row->mScheduleWindow = ESM4::ScheduleWindow{
            ESM4::calendarAddHours(now, -25), ESM4::calendarAddHours(now, -1), 24 };
        step();
        EXPECT_EQ(ai.state(actor)->mPhase, ESM4::PackagePhase::Complete);
        EXPECT_FALSE(MWWorld::scriptHost(world)->hasSpokenDialogueInfo(key(0xd21)));

        row->mSource = ESM4::PackageSource::Script;
        row->mScriptPackage = key(0xd60);
        step();
        EXPECT_EQ(ai.state(actor)->mPhase, ESM4::PackagePhase::Act);
    }
}

TEST(OblivionCreatureFind, RestoredHuntReacquiresUnavailableAndDefeatedCreatureTargets)
{
    const auto find = record(ESM4::REC_PACK, 0xd60,
        sub(ESM::fourCC("EDID"), std::string("FindCreatureGroup\0", 18))
        + sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{ char(0), char(0xff), char(0), char(20) })
        + sub(ESM::fourCC("PSDT"), std::string{ char(0xff), char(0xff), char(0), char(0xff) } + bytes(0u))
        + sub(ESM::fourCC("PTDT"), bytes(1u) + bytes(0xd61u) + bytes(2u)));
    SwitchFixture f(false, false, find, 1, false);
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    const auto actor = f.mActor.getCellRef().getFormKey();
    auto hunter = *store.search<ESM4::Npc>(key(0x800));
    hunter.mAIPackageKeys = { key(0xd60) };
    store.getWritable<ESM4::Npc>().insertStatic(hunter, key(0x800));

    MWClass::ESM4Creature::registerSelf();
    ESM4::Creature creature{};
    creature.mId = { 0xd61, hunter.mId.mContentFile };
    creature.mFormKey = key(0xd61);
    creature.mAttackReach = 64;
    creature.mData.health = 20;
    creature.mBaseConfig.tes4.levelOrOffset = 1;
    store.getWritable<ESM4::Creature>().insertStatic(creature, creature.mFormKey);
    auto& cell = *f.mActor.getCell();
    MWWorld::Ptr first, second;
    for (const unsigned id : { 0xd62u, 0xd63u })
    {
        ESM4::ActorCreature placed{};
        placed.mId = { id, hunter.mId.mContentFile };
        placed.mFormKey = key(id);
        placed.mBaseObj = creature.mId;
        placed.mBaseKey = creature.mFormKey;
        placed.mParent = store.search<ESM4::Cell>(key(0xb04))->mId;
        placed.mPos.pos[1] = id == 0xd62 ? 150.f : 300.f;
        store.getWritable<ESM4::ActorCreature>().insertStatic(placed, placed.mFormKey);
        MWWorld::LiveCellRef<ESM4::Creature> reference(placed, store.search<ESM4::Creature>(creature.mFormKey));
        const MWWorld::Ptr target(cell.insert(&reference), &cell);
        world.getWorldModel().registerPtr(target);
        ASSERT_TRUE(MWWorld::Game::activateActor(world, target));
        target.getRefData().disable();
        if (id == 0xd62)
            first = target;
        else
            second = target;
    }

    MWMechanics::OblivionAiService ai(world);
    for (int i = 0; i < 3; ++i)
        ai.update(f.mActor, .04f, true);
    auto interrupted = f.capture();
    ai.capture(interrupted);
    const auto missing = std::ranges::find(interrupted.mActorAi, actor, &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(missing, interrupted.mActorAi.end());
    ASSERT_EQ(missing->mPackage, key(0xd60));
    ASSERT_EQ(missing->mPhase, ESM4::PackagePhase::Interrupted);
    ASSERT_EQ(missing->mInterruptionReason, "target-unresolved");
    ASSERT_TRUE(missing->mTarget.isNull());
    first.getRefData().enable();
    second.getRefData().enable();
    for (const bool highProcess : { true, false })
    {
        SCOPED_TRACE(highProcess);
        missing->mTier = highProcess ? ESM4::ProcessTier::High : ESM4::ProcessTier::Low;
        ai.restore(ESM4::RuntimeState::deserializeBinary(interrupted.serializeBinary()));
        for (int i = 0; i < 3; ++i)
        {
            ai.update(f.mActor, highProcess ? .04f : .25f, highProcess);
            if (const auto* selected = ai.state(actor); selected && !selected->mTarget.isNull())
                break;
        }
        const auto* resumed = ai.state(actor);
        ASSERT_NE(resumed, nullptr);
        EXPECT_EQ(resumed->mPackage, key(0xd60));
        EXPECT_EQ(resumed->mTarget, key(0xd62));
        EXPECT_NE(resumed->mInterruptionReason, "target-unresolved");
    }
    auto saved = f.capture();
    ai.capture(saved);
    const auto row = std::ranges::find(saved.mActorAi, actor, &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(row, saved.mActorAi.end());
    ASSERT_EQ(row->mPackage, key(0xd60));
    ASSERT_EQ(row->mTarget, key(0xd62));
    MWMechanics::combatService(world)->publishNonPlayerLife(
        first, { key(0xd62), creature.mFormKey, ESM4::ActorLifePhase::Dead, 0.f, {} });
    for (const bool highProcess : { true, false })
    {
        SCOPED_TRACE(highProcess);
        row->mPhase = ESM4::PackagePhase::Complete;
        row->mTier = highProcess ? ESM4::ProcessTier::High : ESM4::ProcessTier::Low;
        ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        ai.update(f.mActor, highProcess ? .04f : .25f, highProcess);
        const auto* updated = ai.state(actor);
        ASSERT_NE(updated, nullptr);
        EXPECT_EQ(updated->mPackage, key(0xd60));
        EXPECT_EQ(updated->mTarget, key(0xd63));
        EXPECT_NE(updated->mPhase, ESM4::PackagePhase::Complete);
    }
}

TEST(OblivionConversation, FindStopsWithinAuthoredRangeBeforeWalkingIntoMovingPartner)
{
    for (bool shifted : {false,true})
    {
        const auto find = record(ESM4::REC_PACK,0xd60,
            sub(ESM::fourCC("EDID"),std::string("FindConversationPartner\0",24))
            + sub(ESM::fourCC("PKDT"),bytes(0u) + std::string{char(0),char(0xff),char(0),char(20)})
            + sub(ESM::fourCC("PSDT"),std::string{char(0xff),char(0xff),char(0),char(0xff)} + bytes(0u))
            + sub(ESM::fourCC("PTDT"),bytes(0u) + bytes(0xa02u) + bytes(200u)));
        SwitchFixture f(shifted,false,conversationRecords() + find,10);
        auto& world = f.mFixture.mWorld;
        const auto listener = conversationPartner(f);
        auto position = listener.getRefData().getPosition();
        position.pos[1] = 150;
        listener.getRefData().setPosition(position);
        // A real public Physics/VFS admission supplies the contact bodies.
        // There is no renderer or mocked contact-acquisition result.
        osg::ref_ptr<osg::Geode> model = new osg::Geode;
        osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry;
        osg::ref_ptr<osg::Vec3Array> vertices = new osg::Vec3Array;
        for (const float z : {0.f, 128.f})
            for (const auto xy : {osg::Vec2f(-16,-16), osg::Vec2f(16,-16), osg::Vec2f(16,16), osg::Vec2f(-16,16)})
                vertices->push_back(osg::Vec3f(xy.x(), xy.y(), z));
        geometry->setVertexArray(vertices);
        osg::ref_ptr<osg::DrawElementsUInt> triangles = new osg::DrawElementsUInt(GL_TRIANGLES);
        for (const unsigned index : {0u,2u,1u,0u,3u,2u,4u,5u,6u,4u,6u,7u,
                 0u,1u,5u,0u,5u,4u,1u,2u,6u,1u,6u,5u,2u,3u,7u,2u,7u,6u,3u,0u,4u,3u,4u,7u})
            triangles->push_back(index);
        geometry->addPrimitiveSet(triangles);
        model->addDrawable(geometry);
        ASSERT_TRUE(osgDB::writeNodeFile(*model, (f.mFixture.mDirectory / "hit-actor.osgt").string()));
        f.mFixture.mVfs.addArchive(std::make_unique<VFS::FileSystemArchive>(f.mFixture.mDirectory));
        f.mFixture.mVfs.buildIndex();
        auto* scene = f.mFixture.mResources.getSceneManager();
        scene->setShaderPath(std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR) / "files/shaders");
        auto defines = Shader::getDefaultDefines();
        for (const auto& [name, value] : SceneUtil::ShadowManager::getShadowsDisabledDefines())
            defines[name] = value;
        osg::ref_ptr<SceneUtil::LightManager> lights
            = new SceneUtil::LightManager(SceneUtil::LightSettings{}, &f.mFixture.mResources);
        for (const auto& [name, value] : lights->getLightDefines()) defines[name] = value;
        scene->getShaderManager().setGlobalDefines(defines);
        auto& physics = world.initializePhysics(new osg::Group);
        for (const auto& ptr : {listener, f.mActor})
        {
            ptr.getRefData().setBaseNode(new SceneUtil::PositionAttitudeTransform);
            physics.addActor(ptr, VFS::Path::Normalized("hit-actor.osgt"));
        }

        ASSERT_TRUE(world.getLOS(f.mActor,listener));
        const auto facingPartner = f.mActor.getRefData().getPosition();
        EXPECT_TRUE(MWMechanics::oblivionScriptLineOfSight(world, f.mActor, listener));
        auto facingAway = facingPartner;
        facingAway.rot[2] = osg::PI;
        f.mActor.getRefData().setPosition(facingAway);
        position.rot[2] = osg::PI;
        listener.getRefData().setPosition(position);
        EXPECT_FALSE(MWMechanics::oblivionScriptLineOfSight(world, f.mActor, listener));
        EXPECT_TRUE(MWMechanics::oblivionScriptLineOfSight(world, listener, f.mActor));
        f.mActor.getRefData().setPosition(facingPartner);
        position.rot[2] = 0;
        listener.getRefData().setPosition(position);
        auto& ai = *MWMechanics::packageService(world);
        ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd60)));
        auto saved = f.capture();
        auto actor = std::ranges::find(saved.mActorAi,key(0xa00),&ESM4::RuntimeActorAiState::mActor);
        ASSERT_NE(actor,saved.mActorAi.end());
        actor->mPhase = ESM4::PackagePhase::Path;
        actor->mTarget = listener.getCellRef().getFormKey();
        actor->mTier = ESM4::ProcessTier::High;
        ai.restore(saved);
        const auto before = f.mActor.getRefData().getPosition();
        ai.update(f.mActor,.05f,true);
        ASSERT_EQ(ai.state(key(0xa00))->mPhase,ESM4::PackagePhase::Arrive);
        EXPECT_EQ(f.mActor.getRefData().getPosition(),before);
        EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
        ai.update(f.mActor,.05f,true);
        ASSERT_EQ(ai.state(key(0xa00))->mPhase,ESM4::PackagePhase::Act);
        // Restore before commit: speech and package completion occur once.
        ai.restore(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
        ai.commitPendingTransitions();
        const auto* scripts = MWWorld::scriptHost(world);
        EXPECT_EQ(ai.state(key(0xa00))->mPhase,ESM4::PackagePhase::Act);
        EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(0xd21)));
        EXPECT_FALSE(scripts->hasSpokenDialogueInfo(key(0xd41)));
        auto mid = MWWorld::Game::captureRuntimeState(world);
        ai.restore(ESM4::RuntimeState::deserializeBinary(mid.serializeBinary()));
        for (const auto info : {0xd41u, 0xd51u})
        {
            ai.commitPendingTransitions();
            EXPECT_TRUE(scripts->hasSpokenDialogueInfo(key(info)));
            EXPECT_EQ(ai.state(key(0xa00))->mPhase,ESM4::PackagePhase::Act);
        }
        ai.commitPendingTransitions();
        EXPECT_EQ(ai.state(key(0xa00))->mPhase,ESM4::PackagePhase::Complete);
        const auto after = MWWorld::Game::captureRuntimeState(world);
        ai.restore(ESM4::RuntimeState::deserializeBinary(after.serializeBinary()));
        ai.commitPendingTransitions();
        const auto resumed = MWWorld::Game::captureRuntimeState(world);
        EXPECT_EQ(resumed.mSpokenDialogueInfos,after.mSpokenDialogueInfos);
        EXPECT_EQ(resumed.mQuests,after.mQuests);
    }
}

TEST(OblivionTutorialDoor, EscortReturnsThroughPreviousDoorWhenPlayerCrossesFirst)
{
    MWClass::ESM4Door::registerSelf();
    const auto escort = record(ESM4::REC_PACK, 0xd60,
        sub(ESM::fourCC("PKDT"), bytes(4u) + std::string{char(2), char(0), char(0), char(0)})
        + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
        + sub(ESM::fourCC("PLDT"), bytes(0u) + bytes(0xd03u) + bytes(0u))
        + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0x14u) + bytes(350u)));
    SwitchFixture f(true, false, sameCellTeleportRecords(true, true) + escort, 9, false);
    auto& world = f.mFixture.mWorld;
    auto pack = *world.getStore().search<ESM4::AIPackage>(key(0xd60));
    pack.mTargetData.mReferenceKey = ESM::FormKey::dynamic("player", 1);
    world.getStore().getWritable<ESM4::AIPackage>().insertStatic(pack, key(0xd60));
    auto& ai = *MWMechanics::packageService(world);
    const auto actor = f.mActor.getCellRef().getFormKey();
    ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd60)));
    world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
    for (int i = 0; i < 8 && ai.state(actor)->mPhase != ESM4::PackagePhase::Path; ++i)
        ai.updateUnloaded(.25f);
    ASSERT_EQ(ai.state(actor)->mDoor, key(0xd01));
    // The previous package brought the escort into the starting room.
    auto saved = f.capture();
    auto row = std::ranges::find(saved.mActorAi, actor, &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(row, saved.mActorAi.end());
    row->mLastTransitionDoor = key(0xd02);
    row->mTransitionGeneration = 1;
    const ESM::FormKeyResolver ids(world.getContentFiles());
    world.getPlayer().setCell(&world.getWorldModel().getCell(ESM::RefId(*ids.toFormId(key(0xd06)))));
    ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
    for (int i = 0; i < 80 && ai.state(actor)->mCell == key(0xb04); ++i)
        ai.updateUnloaded(.25f);
    ASSERT_EQ(ai.state(actor)->mCell, key(0xd06));
    EXPECT_EQ(ai.state(actor)->mLastTransitionDoor, key(0xd01));

    // When the player is behind, the escort must still wait at the landing.
    world.getPlayer().setCell(f.mSwitch.getCell());
    for (int i = 0; i < 12; ++i)
        ai.updateUnloaded(.25f);
    EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[0], 1024);
    EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
}

TEST(OblivionTutorialDoor, ForeignCellTeleportUsesFloorApproachAndFinishesOnlyAtDestinationAfterRestore)
{
    for (bool shifted : {false,true})
    {
        SwitchFixture f(shifted,false,sameCellTeleportRecords(true,true),8);
        auto& world = f.mFixture.mWorld;
        auto& ai = *MWMechanics::packageService(world);
        const auto actor = f.mActor.getCellRef().getFormKey();
        ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        for (int i=0;i<80 && ai.state(actor)->mPhase != ESM4::PackagePhase::Door;++i) ai.updateUnloaded(.25f);
        ASSERT_EQ(ai.state(actor)->mPhase,ESM4::PackagePhase::Door);
        EXPECT_EQ(ai.state(actor)->mDoor,key(0xd01));
        EXPECT_EQ(ai.state(actor)->mCell,key(0xb04));
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[2],0);
        EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
        const auto saved = f.capture();
        ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        for (int i=0;i<4 && ai.state(actor)->mLastTransitionDoor.isNull();++i) ai.updateUnloaded(.25f);
        ASSERT_EQ(ai.state(actor)->mLastTransitionDoor,key(0xd01));
        EXPECT_EQ(ai.state(actor)->mCell,key(0xd06));
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[0],1024);
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[2],0);
        EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
        for (int i=0;i<80 && f.capture().mPendingPackageDone.empty();++i) ai.updateUnloaded(.25f);
        const auto complete = f.capture();
        ASSERT_EQ(complete.mPendingPackageDone.size(),1u);
        EXPECT_EQ(complete.mPendingPackageDone.front().mPackage,key(0xd05));
        EXPECT_NEAR(ai.state(actor)->mLastValidPosition.pos[0],1280,64);
    }
}

TEST(OblivionTutorialDoor, SourcePathgridOpeningRetriesStalledCrossCellTravel)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool reloadAfterOpening : {false, true})
    {
        SCOPED_TRACE(reloadAfterOpening);
        SwitchFixture f(false, false, sameCellTeleportRecords(true, true), 8);
        auto& world = f.mFixture.mWorld;
        auto& paths = MWWorld::gamePathgrids(world.getStore());
        auto source = *world.getStore().search<ESM4::Pathgrid>(key(0xd04));
        source.mData = 3;
        source.mNodes.push_back({64, 0, 0, 2, 0, 0});
        source.mLinks = {{0, 2}, {2, 0}, {2, 1}, {1, 2}};
        paths.registerPathgrid(source, key(0xb04));

        auto& ai = *MWMechanics::packageService(world);
        const auto actor = f.mActor.getCellRef().getFormKey();
        ASSERT_TRUE(ai.setPathPoint(key(0xd04), 2, false));
        ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd05)));
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        for (int i = 0; i < 16; ++i)
            ai.updateUnloaded(.25f);
        ASSERT_EQ(ai.state(actor)->mPhase, ESM4::PackagePhase::Stalled);
        ASSERT_EQ(ai.state(actor)->mDestinationCell, key(0xd06));
        ASSERT_TRUE(ai.state(actor)->mPathgrid.isNull());
        EXPECT_EQ(ai.state(actor)->mTransitionGeneration, 0u);

        ASSERT_TRUE(ai.setPathPoint(key(0xd04), 2, true));
        if (reloadAfterOpening)
            ai.restore(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
        for (int i = 0; i < 80 && f.capture().mPendingPackageDone.empty(); ++i)
            ai.updateUnloaded(.25f);
        EXPECT_EQ(ai.state(actor)->mCell, key(0xd06));
        EXPECT_EQ(ai.state(actor)->mLastTransitionDoor, key(0xd01));
        EXPECT_EQ(ai.state(actor)->mTransitionGeneration, 1u);
        EXPECT_EQ(f.capture().mPendingPackageDone.size(), 1u);
    }
}

TEST(OblivionTutorialDoor, DisconnectedOnwardExitDoesNotCreateAnAbstractDoorLoop)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool shifted : {false, true})
        for (const unsigned directions : {0u, 1u, 2u, 3u})
        {
            const bool connected = (directions & 1u) != 0;
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(directions);
            const auto group = [](unsigned kind, unsigned label, const std::string& data) {
                return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
                    + bytes(label) + bytes(kind) + bytes(0u) + data;
            };
            const auto placed = [](unsigned id, unsigned base, float x, unsigned target = 0, float landing = 0) {
                auto data = sub(ESM::fourCC("NAME"), bytes(base))
                    + sub(ESM::fourCC("DATA"), bytes(std::array<float,6>{x,0,0,0,0,0}));
                if (target) data += sub(ESM::fourCC("XTEL"), bytes(target)
                    + bytes(std::array<float,6>{landing,0,0,0,0,0}));
                return record(ESM4::REC_REFR, id, data);
            };
            // A -> B -> C looks connected at CELL granularity. Both B's
            // onward exit and A's direct exit to C are in disconnected
            // components. Cell-only plans therefore alternate A -> B -> A;
            // each room appears to offer a route through the other one.
            auto extra = sameCellTeleportRecords(true, true, false, placed(0xd14,0xd00,512,0xd15,4096));
            extra += group(6, 0xd06, group(9, 0xd06, placed(0xd10,0xd00,2048,0xd11,4096)));
            extra += group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xd16,
                sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))));
            extra += group(6, 0xd16, group(9, 0xd16,
                placed(0xd11,0xd00,4096,0xd10,2048) + placed(0xd13,0xb00,4224)
                + placed(0xd15,0xd00,4096,0xd14,512)));
            SwitchFixture f(shifted, false, extra, 14, false);
            auto& world = f.mFixture.mWorld;
            auto& store = world.getStore();
            ASSERT_EQ(store.search<ESM4::Reference>(key(0xd14))->mParent,
                store.search<ESM4::Cell>(key(0xb04))->mId);
            auto package = *store.search<ESM4::AIPackage>(key(0xd05));
            package.mLocationData.mReferenceKey = key(0xd13);
            store.getWritable<ESM4::AIPackage>().insertStatic(package, key(0xd05));
            auto middle = *store.search<ESM4::Pathgrid>(key(0xd07));
            middle.mData = 3;
            middle.mNodes.push_back({2048,0,0,0,0,0});
            if (directions & 1u)
                middle.mLinks.push_back({1,2});
            if (directions & 2u)
                middle.mLinks.push_back({2,1});
            ESM4::Pathgrid goal{};
            goal.mFormKey = key(0xd17); goal.mData = 2;
            goal.mNodes = {{4096,0,0,1,0,0},{4224,0,0,1,0,0}};
            goal.mLinks = {{0,1},{1,0}};
            auto& paths = MWWorld::gamePathgrids(store);
            auto origin = *store.search<ESM4::Pathgrid>(key(0xd04));
            origin.mData = 3;
            origin.mNodes.push_back({512,0,0,0,0,0});
            paths.registerPathgrid(origin,key(0xb04));
            paths.registerPathgrid(middle,key(0xd06));
            paths.registerPathgrid(goal,key(0xd16));
            ASSERT_FALSE(paths.route({key(0xd04),0},{key(0xd04),2}));
            ASSERT_EQ(bool(paths.route({key(0xd07),0},{key(0xd07),2})),connected);
            auto& ai = *MWMechanics::packageService(world);
            const auto actor = key(0xa00);
            ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
            ASSERT_EQ(ai.state(actor)->mCell,key(0xb04));
            ASSERT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[0],0.f);
            world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
            for (int i = 0; i < 256; ++i) ai.updateUnloaded(.25f);
            if (connected)
            {
                EXPECT_EQ(ai.state(actor)->mCell,key(0xd16));
                EXPECT_EQ(ai.state(actor)->mTransitionGeneration,2u);
                EXPECT_EQ(f.capture().mPendingPackageDone.size(),1u);
            }
            else
            {
                EXPECT_EQ(ai.state(actor)->mCell,key(0xb04));
                EXPECT_EQ(ai.state(actor)->mTransitionGeneration,0u);
                EXPECT_EQ(ai.state(actor)->mPhase,ESM4::PackagePhase::Stalled);
                EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
                ai.restore(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
                for (int i = 0; i < 32; ++i) ai.updateUnloaded(.25f);
                EXPECT_EQ(ai.state(actor)->mTransitionGeneration,0u);
                // Rebuilding the topology after a graph change must
                // admit the now usable onward path, without a new service.
                middle.mLinks.push_back({1,2});
                middle.mLinks.push_back({2,1});
                paths.registerPathgrid(middle,key(0xd06));
                world.getWorldModel().registerPtr(f.mActor);
                ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
                world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
                for (int i = 0; i < 256; ++i) ai.updateUnloaded(.25f);
                EXPECT_EQ(ai.state(actor)->mCell,key(0xd16));
                EXPECT_EQ(ai.state(actor)->mTransitionGeneration,2u);
            }
        }
}

TEST(OblivionTutorialDoor, AbstractRouteCannotLeaveADisabledOrLockedOnlyExitAcrossRestore)
{
    for (const bool shifted : {false, true})
        for (const bool locked : {false, true})
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(locked);
            MWClass::ESM4Door::registerSelf();
            SwitchFixture f(shifted, false, sameCellTeleportRecords(true, true), 8, false);
            auto& world = f.mFixture.mWorld;
            auto& ai = *MWMechanics::packageService(world);
            MWWorld::Ptr door;
            f.mActor.getCell()->forEach([&](const MWWorld::Ptr& candidate) {
                if (candidate.getCellRef().getFormKey() == key(0xd01)) door = candidate;
                return true;
            }, true);
            ASSERT_FALSE(door.isEmpty());
            world.getWorldModel().registerPtr(door);
            // Admit the package normally, then change the physical door
            // before its first abstract route query. No renderer is required.
            ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd05)));
            world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
            if (locked) door.getCellRef().lock(100);
            else door.getRefData().disable();
            for (int i = 0; i < 16; ++i) ai.updateUnloaded(.25f);
            const auto* state = ai.state(key(0xa00));
            ASSERT_NE(state, nullptr);
            EXPECT_EQ(state->mCell, key(0xb04));
            EXPECT_TRUE(state->mDoor.isNull());
            EXPECT_TRUE(state->mLastTransitionDoor.isNull());
            EXPECT_EQ(state->mPhase, ESM4::PackagePhase::Stalled);
            EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
            ai.restore(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
            for (int i = 0; i < 16; ++i) ai.updateUnloaded(.25f);
            EXPECT_EQ(ai.state(key(0xa00))->mCell, key(0xb04));
            EXPECT_TRUE(ai.state(key(0xa00))->mLastTransitionDoor.isNull());
            EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
        }
}

TEST(OblivionTutorialDoor, ScriptRelockRestoresPlacedDifficultyAndAcceptsExplicitLevel)
{
    for (const bool shifted : { false, true })
    {
        MWClass::ESM4Door::registerSelf();
        SwitchFixture fixture(shifted, false, sameCellTeleportRecords(true, true, true), 8);
        auto& world = fixture.mFixture.mWorld;
        auto* scripts = MWWorld::scriptHost(world);
        ASSERT_NE(scripts, nullptr);
        ObScript::RuntimeContext context;
        context.mSelf = key(0xd01);
        const auto door = fixture.mActor.getCell()->getPtr(ESM::RefId(world.getStore().search<ESM4::Door>(key(0xd00))->mId));
        ASSERT_FALSE(door.isEmpty());
        ASSERT_EQ(door.getCellRef().getFormKey(), context.mSelf);
        ASSERT_EQ(door.getCellRef().getLockLevel(), 64);
        scripts->call("Unlock", {}, {}, context, {});
        ASSERT_FALSE(door.getCellRef().isLocked());
        // A successful pick also clears the live level. The prison INFO
        // relocks all cell doors with no arguments on the next admission.
        door.getCellRef().setLockLevel(0);
        scripts->call("Lock", {}, {}, context, {});
        EXPECT_TRUE(door.getCellRef().isLocked());
        EXPECT_EQ(door.getCellRef().getLockLevel(), 64);
        scripts->call("Lock", {}, { std::int64_t(30) }, context, {});
        EXPECT_EQ(door.getCellRef().getLockLevel(), 30);
    }
}

TEST(OblivionTutorialDoor, OwnedLockedTeleportRetainsLockAcrossAbstractTransitionAndActivationDenial)
{
    for (bool shifted : {false,true})
    {
        MWClass::ESM4Door::registerSelf();
        SwitchFixture f(shifted,false,sameCellTeleportRecords(true,true,true),8);
        auto& world = f.mFixture.mWorld;
        auto& ai = *MWMechanics::packageService(world);
        const auto actor = f.mActor.getCellRef().getFormKey();
        ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        for (int i=0;i<80 && ai.state(actor)->mPhase != ESM4::PackagePhase::Door;++i) ai.updateUnloaded(.25f);
        ASSERT_EQ(ai.state(actor)->mPhase,ESM4::PackagePhase::Door);
        const auto saved = f.capture();
        world.getWorldModel().registerPtr(f.mActor);
        ai.restore(saved);
        auto* base = world.getStore().search<ESM4::Door>(key(0xd00));
        ASSERT_NE(base,nullptr);
        const auto door = f.mActor.getCell()->getPtr(ESM::RefId(base->mId));
        ASSERT_FALSE(door.isEmpty());
        ASSERT_TRUE(door.getCellRef().isLocked());
        // Ordinary activation has no key and leaves both the actor and lock.
        MWWorld::Game::activateReferenceDefault(world, door,f.mActor);
        EXPECT_EQ(f.mActor.getCell(),world.getPlayerPtr().getCell());
        EXPECT_TRUE(door.getCellRef().isLocked());
        // The headless fixture proves authorization and ordinary-activation
        // denial. Rendered course covers the resident World/Scene cell move.
        world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
        for (int i=0;i<4 && ai.state(actor)->mLastTransitionDoor.isNull();++i) ai.updateUnloaded(.25f);
        EXPECT_EQ(ai.state(actor)->mLastTransitionDoor,key(0xd01));
        EXPECT_EQ(ai.state(actor)->mCell,key(0xd06));
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[0],1024);
        EXPECT_FLOAT_EQ(ai.state(actor)->mLastValidPosition.pos[2],0);
        EXPECT_TRUE(door.getCellRef().isLocked());
        EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
    }
}

TEST(OblivionTutorialAction, PotionUseRestoresNativeDamageAndConsumesExactlyOne)
{
    for (bool shifted : {false, true})
    {
        TestingOpenMW::InventoryWindowManager windows;
        SwitchFixture f(shifted);
        f.mFixture.mEnvironment.setWindowManager(windows);
        auto& world = f.mFixture.mWorld;
        auto& store = world.getStore();
        auto& service = *MWMechanics::combatService(world);
        const auto actor = f.mActor;
        const auto actorKey = actor.getCellRef().getFormKey();
        const auto file = store.search<ESM4::Npc>(key(0x800))->mId.mContentFile;
        ESM4::Potion potion{};
        potion.mId = {0xc00, file};
        potion.mEffects = {{ESM::fourCC("REHE"), 20, 0, 0, 0, 8, {}}};
        store.getWritable<ESM4::Potion>().insertStatic(potion, key(0xc00));
        ESM4::EffectSetting effect{};
        effect.mId = {0xc01, file};
        effect.mEffectCode = ESM::fourCC("REHE");
        effect.mData = ESM4::EffectSettingData{0x01000870, 10.f, 8, 5, -1};
        store.getWritable<ESM4::EffectSetting>().insertStatic(effect, key(0xc01));
        ESM::Potion shared{};
        shared.blank();
        shared.mId = ESM::RefId(potion.mId);
        store.insertStatic(shared);
        MWClass::Potion::registerSelf();
        auto& inventory = actor.getClass().getContainerStore(actor);
        const auto item = *inventory.add(shared.mId, 3, false);
        service.changeNonPlayerHealth(actor, -30.f, {}, false, {});
        const auto before = *service.findActorValues(actorKey);
        ASSERT_TRUE(actor.getClass().consume(item, actor));
        EXPECT_EQ(inventory.count(shared.mId), 2);
        EXPECT_FLOAT_EQ(service.getNonPlayerValue(actor, 8),
            ESM4::composeActorValue(before.mValues[8], before.mOwner, before.mProcess) + 20.f);
        EXPECT_EQ(service.findActorValues(actorKey)->mValues[8].mModifiers[0], before.mValues[8].mModifiers[0]);
        EXPECT_EQ(service.findActorValues(actorKey)->mValues[8].mModifiers[1], before.mValues[8].mModifiers[1]);
        ASSERT_TRUE(actor.getClass().consume(item, actor));
        EXPECT_EQ(inventory.count(shared.mId), 1);
        EXPECT_FLOAT_EQ(service.findActorValues(actorKey)->mValues[8].mModifiers[2].value_or(0.f), 0.f);
        const auto healed = *service.findActorValues(actorKey);
        // A supported first effect cannot leak through an unsupported tail.
        potion.mEffects.push_back({ESM::fourCC("RESP"), 50, 0, 10, 0, 9, {}});
        store.getWritable<ESM4::Potion>().insertStatic(potion, key(0xc00));
        EXPECT_FALSE(actor.getClass().consume(item, actor));
        EXPECT_EQ(inventory.count(shared.mId), 1);
        EXPECT_EQ(*service.findActorValues(actorKey), healed);
        ESM4::RuntimeState saved;
        saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        saved.mPlayer.mCell = key(0xb04);
        saved.mPlayer.mRace = key(0x810);
        saved.mPlayer.mClass = key(0xb05);
        ESM4::RuntimeReferenceState savedActor;
        savedActor.mKey = actorKey;
        savedActor.mBase = healed.mBase;
        savedActor.mCell = saved.mPlayer.mCell;
        saved.mReferences.push_back(savedActor);
        service.capture(saved);
        MWMechanics::OblivionCombatService restored;
        restored.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
        EXPECT_EQ(*restored.findActorValues(actorKey), healed);
    }
}

TEST(OblivionTutorialAction, PotionLimitShowsTheNoticeWithoutDebitingARejectedDrink)
{
    struct Notices : TestingOpenMW::InventoryWindowManager
    {
        unsigned mLimit = 0;
        std::string_view getGameSettingString(std::string_view name, std::string_view fallback) override
        {
            return name == "Interface:PotionLimit" ? name : fallback;
        }
        void interactiveMessageBox(std::string_view text, const std::vector<std::string>& buttons, bool, int) override
        {
            EXPECT_EQ(text, "Interface:PotionLimit");
            EXPECT_EQ(buttons, std::vector<std::string>{ "#{sOK}" });
            ++mLimit;
        }
    } windows;
    const auto effect = [](unsigned code, unsigned amount, unsigned duration, unsigned value) {
        return sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(amount) + bytes(0u)
                + bytes(duration) + bytes(0u) + bytes(value));
    };
    const auto records = record(ESM4::REC_ALCH, 0x7fc0f,
        effect(ESM::fourCC("DRAT"), 1, 60, ESM4::AV::Intelligence)
        + effect(ESM::fourCC("DRAT"), 1, 60, ESM4::AV::Willpower)
        + effect(ESM::fourCC("REFA"), 2, 0, ESM4::AV::Fatigue))
        + record(ESM4::REC_ALCH, 0x92ef, effect(ESM::fourCC("FOHE"), 50, 60, ESM4::AV::Health))
        + record(ESM4::REC_GMST, 0xe55, sub(ESM::fourCC("EDID"), std::string("iMagicMaxPotionsNovice") + '\0')
            + sub(ESM::fourCC("DATA"), bytes(std::int32_t{4})));
    SwitchFixture f(false, false, records, 3);
    f.mFixture.mEnvironment.setWindowManager(windows);
    ASSERT_TRUE(f.initializePlayer());
    MWClass::Potion::registerSelf();
    auto& world = f.mFixture.mWorld;
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    const auto add = [&](unsigned form, int count) {
        const auto* potion = world.getStore().search<ESM4::Potion>(key(form));
        return *inventory.add(ESM::RefId(potion->mId), count, false);
    };
    const auto mead = add(0x7fc0f, 6);
    const auto health = add(0x92ef, 3);
    auto& session = Oblivion::playerState(world.getPlayer());
    for (int i = 0; i < 4; ++i)
        ASSERT_TRUE(player.getClass().consume(mead, player));
    EXPECT_FALSE(player.getClass().consume(mead, player));
    EXPECT_EQ(mead.getCellRef().getCount(), 2);
    EXPECT_EQ(session.pendingPotions().size(), 4u);
    EXPECT_EQ(windows.mLimit, 1u);
    session.resumePotions();
    ASSERT_TRUE(player.getClass().consume(health, player));
    EXPECT_FALSE(player.getClass().consume(health, player));
    EXPECT_EQ(health.getCellRef().getCount(), 2);
    EXPECT_EQ(session.pendingPotions().size(), 1u);
    EXPECT_EQ(windows.mLimit, 2u);
}

TEST(OblivionTutorialAction, PotionPickupScriptRunsOncePerTransferAndRetiresAtConsumption)
{
    const auto records = record(ESM4::REC_SCPT, 0xd12,
        sub(ESM::fourCC("EDID"), std::string("PickupScript\0", 13))
        + sub(ESM::fourCC("SCHR"), bytes(ESM4::ScriptHeader{}))
        + sub(ESM::fourCC("SCTX"), "scn PickupScript\nbegin OnAdd\n"
            "if getstage PickupQuest == 0\nsetstage PickupQuest 10\n"
            "else\nsetstage PickupQuest 20\nendif\nend\n"))
        + record(ESM4::REC_ALCH, 0xc00, sub(ESM::fourCC("EDID"), std::string("Bottle\0", 7))
            + sub(ESM::fourCC("SCRI"), bytes(0xd12u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("NEYE")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("NEYE")) + bytes(0u)
                + bytes(0u) + bytes(40u) + bytes(0u) + bytes(8u)))
        + record(ESM4::REC_QUST, 0xd10,
            sub(ESM::fourCC("EDID"), std::string("PickupQuest\0", 12))
            + sub(ESM::fourCC("DATA"), std::string{char(1), char(50)}));
    TestingOpenMW::InventoryWindowManager windows;
    SwitchFixture f(false, false, records, 3);
    f.mFixture.mEnvironment.setWindowManager(windows);
    ASSERT_TRUE(f.initializePlayer());
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    const auto* potion = store.search<ESM4::Potion>(key(0xc00));
    ASSERT_NE(potion, nullptr);
    const ESM::RefId id(potion->mId);
    MWClass::Potion::registerSelf();
    auto* scripts = MWWorld::scriptHost(world);
    ASSERT_TRUE(scripts->hasPotionPickupScript(key(0xc00)));
    const auto* quest = scripts->findQuestState(key(0xd10));
    ASSERT_NE(quest, nullptr);
    const auto stack = *inventory.add(id, 2, false);
    ASSERT_EQ(scripts->dispatchLootedItem(f.mSwitch, stack), stack);
    EXPECT_EQ(quest->mStage, 10);
    EXPECT_TRUE(stack.getCellRef().getNativeScriptOwner().isNull());
    ASSERT_TRUE(player.getClass().consume(stack, player));
    EXPECT_EQ(inventory.count(id), 1);
    ASSERT_TRUE(player.getClass().consume(stack, player));
    EXPECT_EQ(quest->mStage, 10);
    const auto single = *inventory.add(id, 1, false);
    ASSERT_EQ(scripts->dispatchLootedItem(f.mSwitch, single), single);
    EXPECT_EQ(quest->mStage, 20);
    const auto owner = single.getCellRef().getNativeScriptOwner();
    ASSERT_FALSE(owner.isNull());
    ASSERT_TRUE(player.getClass().consume(single, player));
    EXPECT_EQ(inventory.count(id), 0);
    ESM4::RuntimeState saved;
    scripts->capture(saved);
    EXPECT_EQ(std::ranges::find(saved.mScriptInstances, owner, &ESM4::RuntimeScriptInstance::mContext),
        saved.mScriptInstances.end());
    const auto* values = MWMechanics::combatService(world)->findActorValues(ESM::FormKey::dynamic("player", 1));
    ASSERT_NE(values, nullptr);
    ASSERT_EQ(values->mTimedMagic.size(), 3u);
    for (const auto& timer : values->mTimedMagic)
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, timer, nullptr));
}

static void checkScriptedPotion(bool restoration)
{
    ESM4::ScriptHeader header{};
    header.type = 0x100;
    header.variableCount = 1;
    const std::array<std::uint32_t, 6> variable{1, 0, 0, 0, 1, 0};
    const auto records = record(ESM4::REC_SCPT, 0xd12,
        sub(ESM::fourCC("EDID"), std::string("PotionEffect\0", 13))
        + sub(ESM::fourCC("SCHR"), bytes(header))
        + sub(ESM::fourCC("SLSD"), bytes(variable))
        + sub(ESM::fourCC("SCVR"), std::string("uses\0", 5))
        + sub(ESM::fourCC("SCTX"),
            "scn PotionEffect\nshort uses\nbegin ScriptEffectStart\nset uses to uses + 1\n"
            "if uses == 1\nif getstage PotionQuest == 0\nsetstage PotionQuest 10\n"
            "else\nsetstage PotionQuest 20\nendif\nendif\nend\n"))
        + record(ESM4::REC_QUST, 0xd10,
            sub(ESM::fourCC("EDID"), std::string("PotionQuest\0", 12))
            + sub(ESM::fourCC("DATA"), std::string{char(1), char(50)}));
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool mPaused = true;
        bool isGuiMode() const override { return mPaused; }
    } windows;
    SwitchFixture f(false, false, records, 2);
    f.mFixture.mEnvironment.setWindowManager(windows);
    ASSERT_TRUE(f.initializePlayer());
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    const auto file = store.search<ESM4::Npc>(key(0x800))->mId.mContentFile;
    ESM4::Potion potion{};
    potion.mId = {0xc00, file};
    ESM4::SpellScriptEffect effect{};
    effect.mScript = key(0xd12);
    potion.mEffects = {{ESM::fourCC("SEFF"), 0, 0, 0, 0, 8, effect}};
    ESM::Potion shared{};
    shared.blank();
    shared.mId = ESM::RefId(potion.mId);
    store.insertStatic(shared);
    MWClass::Potion::registerSelf();
    const auto item = *inventory.add(shared.mId, 2, false);
    auto* scripts = MWWorld::scriptHost(world);
    const auto* quest = scripts->findQuestState(key(0xd10));
    ASSERT_NE(quest, nullptr);

    auto& service = *MWMechanics::combatService(world);
    const auto health = service.getPlayerValue(8);
    if (restoration)
    {
        ESM4::EffectSetting setting{};
        setting.mId = {0xc01, file};
        setting.mEffectCode = ESM::fourCC("REHE");
        setting.mData = ESM4::EffectSettingData{0x01000870, 10.f, 8, 5, -1, 0, 0, {}, {}};
        store.getWritable<ESM4::EffectSetting>().insertStatic(setting, key(0xc01));
        ASSERT_TRUE(service.changePlayerHealth(world.getPlayer(), -10.f, {}, false, {},
            MWWorld::resolveOblivionPlayerDynamicBaseSettings(store)));
        potion.mEffects.front().mDuration = 1;
        potion.mEffects.insert(potion.mEffects.begin(), {ESM::fourCC("REHE"), 20, 0, 0, 0, 8, {}});
        potion.mEffects.back().mScriptEffect->mScript = key(0xd13);
        store.getWritable<ESM4::Potion>().insertStatic(potion, key(0xc00));
        EXPECT_FALSE(player.getClass().consume(item, player));
        EXPECT_FLOAT_EQ(service.getPlayerValue(8), health - 10.f);
        EXPECT_EQ(inventory.count(shared.mId), 2);
        potion.mEffects.back().mScriptEffect->mScript = effect.mScript;
    }

    potion.mEffects.push_back({ESM::fourCC("RESP"), 50, 0, 10, 0, 9, {}});
    store.getWritable<ESM4::Potion>().insertStatic(potion, key(0xc00));
    EXPECT_FALSE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 2);
    EXPECT_EQ(quest->mStage, 0);

    potion.mEffects.pop_back();
    store.getWritable<ESM4::Potion>().insertStatic(potion, key(0xc00));
    ASSERT_TRUE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 1);
    EXPECT_EQ(quest->mStage, 10);
    EXPECT_FLOAT_EQ(service.getPlayerValue(8), health);
    ASSERT_TRUE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 0);
    EXPECT_EQ(quest->mCompletedStages, (std::vector<std::int32_t>{10, 20}));
    EXPECT_FALSE(player.getClass().consume(item, player));
    if (!restoration)
    {
        EXPECT_TRUE(scripts->playerTimedEffects().empty());
        return;
    }

    scripts->update(2);
    const auto paused = scripts->playerTimedEffects();
    ASSERT_EQ(paused.size(), 1);
    EXPECT_EQ(paused.front().mSource, key(0xc00));
    EXPECT_EQ(paused.front().mScript, effect.mScript);
    EXPECT_DOUBLE_EQ(paused.front().mRemainingSeconds, 1);
    windows.mPaused = false;
    scripts->update(.25);
    auto state = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    scripts->update(1);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());
    scripts->restore(state);
    ASSERT_EQ(scripts->playerTimedEffects().size(), 1);
    EXPECT_DOUBLE_EQ(scripts->playerTimedEffects().front().mRemainingSeconds, .75);
    scripts->update(.75);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());
    const auto timer = std::ranges::find_if(state.mScriptInstances, [](const auto& entry) {
        return entry.mTimedEffect && entry.mTimedEffect->mSource == key(0xc00);
    });
    ASSERT_NE(timer, state.mScriptInstances.end());
    timer->mTimedEffect->mRemainingSeconds = 2;
    EXPECT_THROW(scripts->restore(state), std::invalid_argument);
}

TEST(OblivionTutorialAction, InstantScriptedPotionConsumesOneDoseWithFreshEffectLocals)
{
    checkScriptedPotion(false);
}

TEST(OblivionTutorialAction, ScriptedRestorationPotionValidatesBothPartsAndRestoresOnlyTheTimer)
{
    checkScriptedPotion(true);
}

TEST(OblivionTutorialAction, ScriptedIngredientRequiresAResolvedDoseAndRestoresTheActiveSource)
{
    ESM4::ScriptHeader header{};
    header.type = 0x100;
    const auto records = record(ESM4::REC_SCPT, 0xd12,
        sub(ESM::fourCC("EDID"), std::string("DoseEffect\0", 11))
        + sub(ESM::fourCC("SCHR"), bytes(header))
        + sub(ESM::fourCC("SCTX"),
            "scn DoseEffect\nbegin ScriptEffectStart\nsetstage DoseQuest 10\nend\n"))
        + record(ESM4::REC_QUST, 0xd10,
            sub(ESM::fourCC("EDID"), std::string("DoseQuest\0", 10))
            + sub(ESM::fourCC("DATA"), std::string{char(1), char(50)}));
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool mPaused = true;
        bool isGuiMode() const override { return mPaused; }
    } windows;
    SwitchFixture f(false, false, records, 2);
    f.mFixture.mEnvironment.setWindowManager(windows);
    ASSERT_TRUE(f.initializePlayer());
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    const auto player = world.getPlayerPtr();
    auto* scripts = MWWorld::scriptHost(world);
    auto& inventory = player.getClass().getContainerStore(player);
    ESM4::Ingredient ingredient{};
    ingredient.mId = {0xc00, store.search<ESM4::Npc>(key(0x800))->mId.mContentFile};
    ingredient.mEnchantment.flags = 3;
    ESM4::SpellScriptEffect effect{};
    effect.mName = "Dose";
    effect.mScript = key(0xd11);
    ingredient.mEffects = {{ESM::fourCC("SEFF"), 0, 0, 0, 0, 8, effect}};
    ESM::Ingredient shared{};
    shared.blank();
    shared.mId = ESM::RefId(ingredient.mId);
    store.insertStatic(shared);
    MWClass::Ingredient::registerSelf();
    const auto item = *inventory.add(shared.mId, 2, false);
    const auto publish = [&] { store.getWritable<ESM4::Ingredient>().insertStatic(ingredient, key(0xc00)); };
    publish();
    EXPECT_FALSE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 2);
    ingredient.mEffects.front().mScriptEffect->mScript = {};
    publish();
    ASSERT_TRUE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 1);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());

    ingredient.mEffects.front().mScriptEffect->mScript = key(0xd12);
    publish();
    ASSERT_TRUE(player.getClass().consume(item, player));
    EXPECT_EQ(inventory.count(shared.mId), 0);
    ASSERT_NE(scripts->findQuestState(key(0xd10)), nullptr);
    EXPECT_EQ(scripts->findQuestState(key(0xd10))->mStage, 10);
    const auto sources = Oblivion::Ui::playerEffects(world);
    const auto source = std::ranges::find(sources, shared.mId, &Oblivion::Ui::LiveSource::mId);
    ASSERT_NE(source, sources.end());
    ASSERT_EQ(source->mEffects.size(), 1);
    const auto label = source->mEffects.front().display();
    ASSERT_TRUE(label.mScriptEffect);
    EXPECT_EQ(label.mScriptEffect->mName, "Dose");
    EXPECT_EQ(label.mDuration, 1);
    scripts->update(2);
    ASSERT_EQ(scripts->playerTimedEffects().size(), 1);
    windows.mPaused = false;
    scripts->update(.25);
    auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    scripts->update(1);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());
    scripts->restore(saved);
    const auto live = scripts->playerTimedEffects();
    ASSERT_EQ(live.size(), 1);
    EXPECT_EQ(live.front().mSource, key(0xc00));
    EXPECT_DOUBLE_EQ(live.front().mRemainingSeconds, .75);
    scripts->update(.75);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());
    const auto timer = std::ranges::find_if(saved.mScriptInstances, [](const auto& entry) {
        return entry.mTimedEffect && entry.mTimedEffect->mSource == key(0xc00);
    });
    ASSERT_NE(timer, saved.mScriptInstances.end());
    timer->mTimedEffect->mRemainingSeconds = 1.5;
    EXPECT_THROW(scripts->restore(saved), std::invalid_argument);
}

TEST(OblivionTutorialAction, ScriptedIngredientFinishAddsOneTimedHealthAbilityAfterReload)
{
    ESM4::ScriptHeader header{};
    header.type = 0x100;
    const auto damage = bytes(ESM::fourCC("DGHE"));
    const auto records = record(ESM4::REC_SPEL, 0xd11,
        sub(ESM::fourCC("EDID"), std::string("TestAbility\0", 12))
        + sub(ESM::fourCC("SPIT"), bytes(4u) + bytes(0u) + bytes(0u) + bytes(0u))
        + sub(ESM::fourCC("EFID"), damage)
        + sub(ESM::fourCC("EFIT"), damage + bytes(10u) + bytes(0u) + bytes(1000u) + bytes(0u) + bytes(8u)))
        + record(ESM4::REC_SCPT, 0xd12,
            sub(ESM::fourCC("EDID"), std::string("DelayedDose\0", 12))
            + sub(ESM::fourCC("SCHR"), bytes(header))
            + sub(ESM::fourCC("SCTX"),
                "scn DelayedDose\nbegin ScriptEffectFinish\nif IsEssential == 0\nAddSpell TestAbility\nendif\nend\n"));
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        bool isGuiMode() const override { return false; }
    } windows;
    SwitchFixture f(false, false, records, 2);
    f.mFixture.mEnvironment.setWindowManager(windows);
    ASSERT_TRUE(f.initializePlayer());
    auto& world = f.mFixture.mWorld;
    auto& store = world.getStore();
    auto* scripts = MWWorld::scriptHost(world);
    const auto player = world.getPlayerPtr();
    auto& inventory = player.getClass().getContainerStore(player);
    ESM4::Ingredient ingredient{};
    ingredient.mId = {0xc00, store.search<ESM4::Npc>(key(0x800))->mId.mContentFile};
    ingredient.mEnchantment.flags = 3;
    ESM4::SpellScriptEffect effect{};
    effect.mScript = key(0xd12);
    effect.mVisualEffect = ESM::fourCC("POSN");
    ingredient.mEffects = {{ESM::fourCC("SEFF"), 0, 0, 15, 0, 8, effect}};
    ESM::Ingredient shared{};
    shared.blank();
    shared.mId = ESM::RefId(ingredient.mId);
    store.insertStatic(shared);
    store.getWritable<ESM4::Ingredient>().insertStatic(ingredient, key(0xc00));
    MWClass::Ingredient::registerSelf();
    const auto item = *inventory.add(shared.mId, 2, false);
    const auto live = [&]() -> const ESM4::RuntimeActorValues& {
        return *MWMechanics::combatService(world)->findActorValues(ESM::FormKey::dynamic("player", 1));
    };
    ASSERT_TRUE(player.getClass().consume(item, player));
    scripts->update(.5);
    EXPECT_TRUE(live().mTimedMagic.empty());
    auto state = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    scripts->restore(state);
    scripts->update(.5);
    EXPECT_TRUE(scripts->playerTimedEffects().empty());
    ASSERT_EQ(live().mTimedMagic.size(), 1);
    EXPECT_EQ(live().mTimedMagic.front().mSource, key(0xd11));
    EXPECT_EQ(live().mTimedMagic.front().mDuration, 1000);
    auto values = live();
    auto saved = values.mTimedMagic.front();
    EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr));
    ++saved.mDuration;
    EXPECT_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr), std::invalid_argument);
    const ESM4::SpellEffect shield{ESM::fourCC("SHLD"), 5, 0, 15, 0, 0, {}};
    const ESM4::SpellEffect dispel{ESM::fourCC("DSPL"), 20, 0, 0, 0, 0, {}};
    ASSERT_TRUE(MWWorld::applyActorMagic(store, values, key(0xd15), ESM4::MagicOrigin::Spell, {&shield, 1}, 1));
    ASSERT_EQ(values.mTimedMagic.size(), 2);
    ASSERT_TRUE(MWWorld::applyActorMagic(store, values, key(0xd16), ESM4::MagicOrigin::Spell, {&dispel, 1}, 1));
    ASSERT_EQ(values.mTimedMagic.size(), 1);
    EXPECT_EQ(values.mTimedMagic.front().mSource, key(0xd11));
    EXPECT_FLOAT_EQ(ESM4::advanceTimedMagic(values, .5f, false), 5);
    ASSERT_TRUE(player.getClass().consume(item, player));
    scripts->update(1);
    ASSERT_EQ(live().mTimedMagic.size(), 1);
    EXPECT_EQ(inventory.count(shared.mId), 0);
}

TEST(OblivionTutorialAction, ArmorFacadeUsesNativeClassAndConditionWithoutMorrowindSettings)
{
    struct TooltipWindows : TestingOpenMW::InventoryWindowManager
    {
        bool getFullHelp() const override { return false; }
    };
    for (bool shifted : {false, true})
    {
        TooltipWindows windows;
        SwitchFixture f(shifted);
        f.mFixture.mEnvironment.setWindowManager(windows);
        auto& store = f.mFixture.mWorld.getStore();
        ASSERT_EQ(store.get<ESM::GameSetting>().search("iCuirassWeight"), nullptr);
        ASSERT_EQ(store.get<ESM::GameSetting>().search("iBaseArmorSkill"), nullptr);
        ESM4::Armor native{};
        native.mId = {0xc10, store.search<ESM4::Npc>(key(0x800))->mId.mContentFile};
        native.mGeneralFlags = ESM4::Armor::TYPE_TES4 | ESM4::Armor::TES4_HeavyArmor;
        native.mArmorFlags = ESM4::Armor::TES4_UpperBody;
        native.mData = {1000, 10, 300, .1f};
        store.getWritable<ESM4::Armor>().insertStatic(native, key(0xc10));
        ESM::Armor shared{};
        shared.blank();
        shared.mId = ESM::RefId(native.mId);
        shared.mData.mType = ESM::Armor::Cuirass;
        shared.mData.mWeight = .1f; // Weight does not choose the native armor class.
        shared.mData.mHealth = 300;
        shared.mData.mArmor = 1000;
        store.insertStatic(shared);
        MWClass::Armor::registerSelf();
        MWWorld::ManualRef ref(store, shared.mId);
        auto item = ref.getPtr();
        const auto& cls = static_cast<const MWClass::Armor&>(item.getClass());
        EXPECT_EQ(cls.getEquipmentSkill(item, false), ESM::Skill::HeavyArmor);
        EXPECT_NO_THROW(cls.getUpSoundId(item));
        EXPECT_NO_THROW(cls.getDownSoundId(item));
        const float full = cls.getSkillAdjustedArmorRating(item, f.mActor, &store);
        EXPECT_GT(full, 0.f);
        EXPECT_LE(full, 10.f); // Authored1000 is hundredths, not 1000 armor units.
        item.getCellRef().setNativeItemCondition(150.f);
        EXPECT_NEAR(cls.getSkillAdjustedArmorRating(item, f.mActor, &store), full * .5f, .001f);
        item.getCellRef().setNativeItemCondition(0.f);
        EXPECT_FLOAT_EQ(cls.getSkillAdjustedArmorRating(item, f.mActor, &store), 0.f);
        MWWorld::ESMStore incoming;
        native.mGeneralFlags = ESM4::Armor::TYPE_TES4;
        native.mData.weight = 200.f;
        incoming.getWritable<ESM4::Armor>().insertStatic(native, key(0xc10));
        EXPECT_EQ(cls.getEquipmentSkill(item, &incoming), ESM::Skill::LightArmor);
        EXPECT_EQ(cls.getEquipmentSkill(item, &store), ESM::Skill::HeavyArmor);

        // A real player Combat interface models the Morrowind override that
        // was being called by native item tooltips. Native class/rating must
        // come from the winning TES4 record even while this interface exists.
        TestingOpenMW::VFSTestFile script(R"(
return { interfaceName = 'Combat', interface = {
    getArmorSkill = function() return 'mediumarmor' end,
    getSkillAdjustedArmorRating = function() return 999 end,
} }
)");
        constexpr VFS::Path::NormalizedView path("armor-interface.lua");
        auto vfs = TestingOpenMW::createTestVFS({{path, &script}});
        LuaUtil::ScriptsConfiguration configuration;
        ESM::LuaScriptsCfg scriptsConfig;
        LuaUtil::parseOMWScripts(scriptsConfig, "CUSTOM: armor-interface.lua\n");
        configuration.init(std::move(scriptsConfig), false);
        LuaUtil::LuaState lua(vfs.get(), &configuration);
        const auto player = f.mFixture.mWorld.getPlayerPtr();
        auto scripts = std::make_shared<MWLua::LocalScripts>(&lua, MWLua::LObject(player));
        ASSERT_TRUE(scripts->addCustomScript(*configuration.findId(path)));
        struct ResetPlayerScripts
        {
            MWWorld::Ptr mPlayer;
            ~ResetPlayerScripts() { mPlayer.getRefData().setLuaScripts({}); }
        } resetScripts{player};
        player.getRefData().setLuaScripts(std::move(scripts));
        EXPECT_EQ(cls.getEquipmentSkill(item, true), ESM::Skill::HeavyArmor);
        item.getCellRef().setNativeItemCondition(150.f);
        EXPECT_NEAR(cls.getSkillAdjustedArmorRating(item, f.mActor, true), full * .5f, .001f);
        const float playerRating = cls.getSkillAdjustedArmorRating(item, player, &store);
        EXPECT_NEAR(cls.getSkillAdjustedArmorRating(item, player, true), playerRating, .001f);
        EXPECT_NE(cls.getToolTipInfo(item, 1).text.find("#{sHeavy}"), std::string::npos);
        // The Morrowind hook still applies to an ordinary legacy item.
        auto legacy = shared;
        legacy.mId = ESM::RefId::stringRefId("legacy-lua-armor");
        store.insertStatic(legacy);
        MWWorld::ManualRef legacyRef(store, legacy.mId);
        EXPECT_EQ(cls.getEquipmentSkill(legacyRef.getPtr(), true), ESM::Skill::MediumArmor);
    }
}

TEST(OblivionTutorialAction, SetAvConstructsColdActorBeforeChangingAggression)
{
    SwitchFixture f(false, false, {}, 0, false);
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    auto& combat = *MWMechanics::combatService(world);
    const auto actor = f.mActor.getCellRef().getFormKey();
    const ObScript::Value target = ObScript::ReferenceValue{actor, "Actor"};
    ObScript::RuntimeContext context;
    context.mSelf = f.mSwitch.getCellRef().getFormKey();
    combat.clear();
    ASSERT_FALSE(combat.findActorValues(actor));
    scripts.call("SetAV", target, {std::string("Aggression"), std::int64_t{5}}, context, {});
    ASSERT_TRUE(combat.findActorValues(actor));
    EXPECT_EQ(combat.findActorValues(actor)->mProcess, ESM4::ActorValueProcess::Low);
    ASSERT_TRUE(MWWorld::Game::activateActor(world, f.mActor));
    EXPECT_EQ(combat.getNonPlayerIntegerValue(f.mActor, 33), 5);
    scripts.call("SetAV", target, {std::string("Aggression"), std::int64_t{50}}, context, {});
    EXPECT_EQ(combat.getNonPlayerIntegerValue(f.mActor, 33), 50);
}

TEST(OblivionTutorialAction, MenuModeUsesTheNumberAndPausesPageEventsBehindPrompts)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        MWGui::GuiMode mMode = MWGui::GM_Persuasion;
        bool mPrompt = false;
        bool isGuiMode() const override { return mMode != MWGui::GM_None; }
        bool containsMode(MWGui::GuiMode mode) const override { return mode == mMode; }
        MWGui::GuiMode getMode() const override { return mMode; }
        bool isInteractiveMessageBoxActive() const override { return mPrompt; }
    };
    for (bool shifted : {false, true})
    {
        Windows windows;
        SwitchFixture f(shifted, false, {}, 0, false,
            "scn ActivationReceiver\nshort calls\n"
            "begin MenuMode 1034\nset calls to calls + 1\nend\n"
            "begin MenuMode 1040\nset calls to calls + 10\nend\n"
            "begin MenuMode 1\nset calls to calls + 100\nend\n");
        f.mFixture.mEnvironment.setWindowManager(windows);
        auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
        auto calls = [&] { return scripts.scriptVariable(f.mActor.getCellRef().getFormKey(), 1); };
        ASSERT_TRUE(scripts.dispatchObjectEvent(f.mActor, "menumode"));
        EXPECT_EQ(calls(), 1);
        windows.mPrompt = true;
        EXPECT_FALSE(scripts.dispatchObjectEvent(f.mActor, "menumode"));
        EXPECT_EQ(calls(), 1);
        windows.mPrompt = false;
        windows.mMode = MWGui::GM_Alchemy;
        ASSERT_TRUE(scripts.dispatchObjectEvent(f.mActor, "menumode"));
        EXPECT_EQ(calls(), 11);
        windows.mMode = MWGui::GM_Journal;
        ASSERT_TRUE(scripts.dispatchObjectEvent(f.mActor, "menumode"));
        EXPECT_EQ(calls(), 111);
        ObScript::RuntimeContext context;
        EXPECT_EQ(ObScript::asInteger(scripts.call("MenuMode", {}, {}, context, {})), 1);
        EXPECT_EQ(ObScript::asInteger(scripts.call("MenuMode", {}, {std::int64_t{1}}, context, {})), 1);
        EXPECT_EQ(ObScript::asInteger(scripts.call("MenuMode", {}, {std::int64_t{1040}}, context, {})), 0);
        windows.mMode = MWGui::GM_Rest;
        EXPECT_FALSE(scripts.dispatchObjectEvent(f.mActor, "menumode"));
        EXPECT_EQ(ObScript::asInteger(scripts.call("MenuMode", {}, {std::int64_t{1012}}, context, {})), 1);
        EXPECT_EQ(calls(), 111);
    }
}

TEST(OblivionTutorialAction, PackageDoneActorValueNameDoesNotResolveDialogueTopic)
{
    for (bool shifted : {false, true})
    {
        const auto topic = record(ESM4::REC_DIAL, 0xc20,
            sub(ESM::fourCC("EDID"), std::string("Confidence\0", 11))
            + sub(ESM::fourCC("DATA"), std::string(1, '\0')));
        SwitchFixture f(shifted, false, topic, 1, false,
            "scn ActivationReceiver\nshort calls\nbegin OnPackageDone\n"
            "setav confidence 50\nset calls to GetAV confidence\nend\n");
        auto& world = f.mFixture.mWorld;
        ASSERT_EQ(world.getStore().findEsm4FormKey("Confidence"), key(0xc20));
        auto& scripts = *MWWorld::scriptHost(world);
        ASSERT_TRUE(scripts.dispatchObjectEvent(f.mActor, "onpackagedone"));
        EXPECT_EQ(MWMechanics::combatService(world)->getNonPlayerValue(f.mActor, 34), 50.f);
        EXPECT_EQ(scripts.scriptVariable(f.mActor.getCellRef().getFormKey(), 1), 50.f);
    }
}

TEST(OblivionTutorialAction, PackageEndAliasUsesTheCompletedPackageAsItsFilter)
{
    SwitchFixture f(true, false, {}, 0, false,
        "scn ActivationReceiver\nshort calls\n"
        "begin OnPackageEnd UseSwitch\nset calls to calls + 1\nend\n");
    auto& scripts = *MWWorld::scriptHost(f.mFixture.mWorld);
    const auto actor = f.mActor.getCellRef().getFormKey();
    EXPECT_FALSE(scripts.dispatchObjectEvent(actor, "onpackagechange", key(0xb03)));
    EXPECT_FALSE(scripts.dispatchObjectEvent(actor, "onpackagedone", key(0xb02)));
    ASSERT_TRUE(scripts.dispatchObjectEvent(actor, "onpackagedone", key(0xb03)));
    EXPECT_EQ(scripts.scriptVariable(actor, 1), 1);
}

TEST(OblivionBoundItems, BoundDaggerRequiresWeaponAssociation)
{
    BoundDefinitionFixture f(false, ESM4::EFI_BWDA);
    auto& store = f.mFixture.mWorld.getStore();
    const auto inputs = MWWorld::resolveOblivionNpcBoundAbilityInputs(store, key(0x800));
    ASSERT_EQ(inputs.size(), 1u);
    ASSERT_EQ(inputs.front().mEffects.size(), 3u);
    EXPECT_EQ(inputs.front().mEffects.back().mEffectCode, ESM4::EFI_BWDA);
    EXPECT_EQ(inputs.front().mEffects.back().mItem.mEquippedSlots, ESM4::InventorySlotWeapon);
    auto effect = *store.get<ESM4::EffectSetting>().searchStatic(key(0xe22));
    effect.mData->mFlags = 0x22112; // An armor association cannot supply a dagger.
    store.getWritable<ESM4::EffectSetting>().insertStatic(effect, key(0xe22));
    EXPECT_THROW(MWWorld::resolveOblivionNpcBoundAbilityInputs(store, key(0x800)), std::invalid_argument);
}

TEST(OblivionBoundItems, LaterWeaponAbilityWinsWithoutDroppingEarlierArmorOrSourceIndices)
{
    for (const bool daggerLast : {false, true})
    {
        SCOPED_TRACE(daggerLast);
        BoundDefinitionFixture f(false);
        auto& store = f.mFixture.mWorld.getStore();
        auto daggerEffect = *store.get<ESM4::EffectSetting>().searchStatic(key(0xe22));
        daggerEffect.mId = {0xe30, daggerEffect.mId.mContentFile};
        daggerEffect.mFormKey = key(0xe30);
        daggerEffect.mEffectCode = ESM4::EFI_BWDA;
        store.getWritable<ESM4::EffectSetting>().insertStatic(daggerEffect, key(0xe30));
        auto daggerSpell = *store.get<ESM4::Spell>().searchStatic(key(0xe00));
        daggerSpell.mId = {0xe01, daggerSpell.mId.mContentFile};
        daggerSpell.mFormKey = key(0xe01);
        daggerSpell.mEffects = {daggerSpell.mEffects.back()};
        daggerSpell.mEffects.front().mId = ESM4::EFI_BWDA;
        store.getWritable<ESM4::Spell>().insertStatic(daggerSpell, key(0xe01));
        auto npc = *store.search<ESM4::Npc>(key(0x800));
        const auto mace = store.get<ESM4::Spell>().searchStatic(key(0xe00))->mId;
        npc.mSpell = daggerLast ? std::vector<ESM::FormId>{mace, daggerSpell.mId}
                               : std::vector<ESM::FormId>{daggerSpell.mId, mace};
        store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
        const auto inputs = MWWorld::resolveOblivionNpcBoundAbilityInputs(store, key(0x800));
        ASSERT_EQ(inputs.size(), daggerLast ? 2u : 1u);
        ASSERT_GE(inputs.front().mEffects.size(), 2u);
        EXPECT_EQ(inputs.front().mEffects[0].mEffectCode, ESM4::EFI_MYTH);
        EXPECT_EQ(inputs.front().mEffects[1].mEffectCode, ESM4::EFI_MYHL);
        unsigned weapons = 0;
        for (const auto& ability : inputs)
            for (const auto& effect : ability.mEffects)
                if (effect.mItem.mEquippedSlots == ESM4::InventorySlotWeapon)
                {
                    ++weapons;
                    EXPECT_EQ(effect.mItem.mBoundSource, (ESM4::BoundItemSource{
                        key(daggerLast ? 0xe01 : 0xe00), daggerLast ? 0u : 2u}));
                }
        EXPECT_EQ(weapons, 1u);
    }
}

TEST(OblivionTutorialDoor, DefaultOpenPoseRetainsLockAndSavedCloseOverridesAuthoredOpen)
{
    AnimatedDoorFixture f(true);
    auto& world = f.mFixture.mWorld;
    EXPECT_EQ(f.query(), 1);
    EXPECT_TRUE(f.mDoor.getCellRef().isLocked());
    auto snapshot = MWWorld::Game::captureRuntimeState(world);
    const auto findDoor = [](auto& state) -> auto& {
        return *std::find_if(state.mReferences.begin(), state.mReferences.end(),
            [](const auto& ref) { return ref.mKey == key(0xc01); });
    };
    const auto& captured = findDoor(snapshot);
    EXPECT_EQ(std::get<std::string>(captured.mCustomState.at("obscript.animation_group")), "open");
    EXPECT_EQ(std::get<double>(captured.mCustomState.at("obscript.animation_progress")), 1.0);
    EXPECT_EQ(captured.mLockLevel, 100);
    EXPECT_NO_THROW(MWWorld::Game::prepareSaveState(world,
        ESM4::RuntimeState::deserializeBinary(snapshot.serializeBinary())));
    // The same animation owner used by scripts replaces the initial pose.
    auto& pose = f.mDoor.getRefData().getAnimationState().mScriptedAnims.front();
    pose.mGroup = "close";
    pose.mTime = 1.f;
    MWWorld::scriptHost(world)->persistAnimationState(key(0xc01), "close", 1, false, true);
    EXPECT_EQ(f.query(), 3);
    snapshot = MWWorld::Game::captureRuntimeState(world);
    EXPECT_EQ(std::get<std::string>(findDoor(snapshot).mCustomState.at("obscript.animation_group")), "close");
    EXPECT_TRUE(f.mDoor.getCellRef().isLocked());
}

TEST(OblivionPlayerStatistics, OneAssaultForAnIdleDefenderEvenWhenTheStrikeHasMultipleEffects)
{
    for (bool shifted : {false, true})
    {
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        const std::array<MWWorld::Ptr, 1> residents{ f.mActor };
        auto& combat = *MWMechanics::combatService(world);
        combat.setNonPlayerBaseValue(f.mActor, ESM4::AV::Aggression, 0, residents);
        combat.setNonPlayerBaseValue(f.mActor, ESM4::AV::Responsibility, shifted ? 100 : 0, residents);
        ASSERT_TRUE(MWWorld::isOblivionPeacefulNpc(world, f.mActor));
        EXPECT_FALSE(MWWorld::isOblivionPeacefulNpc(world, world.getPlayerPtr()));
        EXPECT_FALSE(MWWorld::isOblivionPeacefulNpc(world, {}));
        auto& scripts = *MWWorld::scriptHost(world);
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Assaults), 0u);
        ASSERT_TRUE(MWWorld::Game::executeStartCombat(world, f.mActor, world.getPlayerPtr()));
        MWWorld::recordOblivionProvocation(world, f.mActor);
        MWWorld::recordOblivionProvocation(world, f.mActor);
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Assaults), 1u);
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Murders), 0u);
        const auto bounty = shifted ? 40 : 0;
        EXPECT_EQ(combat.crimeBounty(ESM::FormKey::dynamic("player", 1)).value_or(0), bounty);
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::LargestBounty), bounty);
        const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
        EXPECT_EQ(saved.mPlayer.mActorValues.at("pc_misc_stat.31"), 1);
    }
}

TEST(OblivionMagicHit, PlayerSeesTheOtherActorAndOnlyInitiatingAnAttackCountsAsAssault)
{
    struct Windows : TestingOpenMW::InventoryWindowManager
    {
        std::vector<MWWorld::Ptr> mEnemies;
        void setEnemy(const MWWorld::Ptr& actor) override { mEnemies.push_back(actor); }
    };
    for (bool shifted : {false, true})
    {
        Windows windows;
        MenuFixture f(ESM4::INFO_SayOnce, shifted);
        auto& world = f.mFixture.mWorld;
        TestingOpenMW::readNativeSnapshot(f.mFixture, MWWorld::Game::captureRuntimeState(world));
        ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
        const std::array<MWWorld::Ptr, 1> residents{ f.mActor };
        auto& combat = *MWMechanics::combatService(world);
        combat.setNonPlayerBaseValue(f.mActor, ESM4::AV::Aggression, 0, residents);
        combat.setNonPlayerBaseValue(f.mActor, ESM4::AV::Confidence, 100, residents);
        combat.setNonPlayerBaseValue(f.mActor, ESM4::AV::Responsibility, 100, residents);
        const auto player = world.getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const auto key = f.mActor.getCellRef().getFormKey();
        auto& scripts = *MWWorld::scriptHost(world);
        f.mFixture.mEnvironment.setWindowManager(windows);

        MWWorld::OblivionMagicHit{player, player}.notify(world);
        MWWorld::OblivionMagicHit{player, {}}.notify(world);
        MWWorld::OblivionMagicHit{f.mActor, f.mActor}.notify(world);
        EXPECT_TRUE(windows.mEnemies.empty());
        MWWorld::OblivionMagicHit{f.mActor, player}.notify(world);
        MWWorld::OblivionMagicHit{f.mActor, player, true}.notify(world);
        MWWorld::OblivionMagicHit{player, f.mActor, true}.notify(world);
        ASSERT_TRUE(MWWorld::Game::setIgnoreFriendlyHits(world, key, 1));
        MWWorld::OblivionMagicHit{player, f.mActor}.notify(world);
        EXPECT_EQ(windows.mEnemies, std::vector<MWWorld::Ptr>(4, f.mActor));
        EXPECT_FALSE(MWWorld::Game::hasCombatController(world, key).value_or(false));
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Assaults), 0u);
        EXPECT_EQ(combat.crimeBounty(playerKey).value_or(0), 0);

        ASSERT_TRUE(MWWorld::Game::setIgnoreFriendlyHits(world, key, 0));
        MWWorld::OblivionMagicHit{player, f.mActor}.notify(world);
        ASSERT_TRUE(MWWorld::Game::isCombatTarget(world, key, playerKey).value_or(false));
        MWWorld::OblivionMagicHit{player, f.mActor}.notify(world);
        EXPECT_EQ(windows.mEnemies, std::vector<MWWorld::Ptr>(6, f.mActor));
        EXPECT_EQ(scripts.playerMiscStat(ESM4::MiscStat::Assaults), 1u);
        EXPECT_EQ(combat.crimeBounty(playerKey).value_or(0), 40);
    }
}

TEST(OblivionTutorialGreeting, NativeFightScoreDistinguishesFriendlyPositiveAggressionWithoutStartingCombat)
{
    for (bool shifted : {false, true})
    {
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        auto& combat = *MWMechanics::combatService(world);
        // The headless fixture's Player form is800; supply the canonical
        // constructor input explicitly, as the native actor-stats fixtures do.
        ESM4::Npc playerForm{};
        playerForm.mId = {7, 0};
        playerForm.mFormKey = ESM::FormKey::content("Oblivion.esm", 7);
        playerForm.mIsTES4 = true;
        playerForm.mData.attribs = {40,40,40,40,40,40,40,40};
        playerForm.mData.health = 100;
        playerForm.mBaseConfig.tes4.baseSpell = 80;
        playerForm.mBaseConfig.tes4.fatigue = 160;
        world.getStore().getWritable<ESM4::Npc>().insertStatic(playerForm, playerForm.mFormKey);
        combat.initializePlayerActor(world.getPlayer(), world.getStore());
        auto values = *combat.findActorValues(ESM::FormKey::dynamic("player", 1));
        values.mBounty.emplace();
        values.mReputation.emplace();
        combat.publishPlayerValues(world.getPlayer(), values,
            MWWorld::resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
        const std::array<MWWorld::Ptr, 1> residents{f.mActor};
        const auto random = combat.combatRandomState();
        for (int aggression : {0, 5, 100})
        {
            combat.setNonPlayerBaseValue(f.mActor, 33, aggression, residents);
            const auto score = MWMechanics::oblivionPlayerFightScore(world, f.mActor);
            ASSERT_TRUE(score);
            EXPECT_EQ(MWWorld::isOblivionPeacefulNpc(world, f.mActor), aggression != 100);
            if (aggression == 100) EXPECT_GT(*score, 0);
            else EXPECT_LE(*score, 0);
            EXPECT_FALSE(MWWorld::Game::hasCombatController(world, f.mActor.getCellRef().getFormKey()).value_or(false));
            EXPECT_EQ(combat.combatRandomState(), random);
        }
        EXPECT_FALSE(MWMechanics::oblivionPlayerFightScore(world, {}));
    }
}

TEST(OblivionTutorialAction, PackageWaitPersistsAndStopWaitingResumesWithoutReplacingSelection)
{
    for (const bool shifted : {false, true})
        for (const bool high : {false, true})
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(high);
            const auto makePack = [](unsigned id, unsigned flags, char type) {
                return record(ESM4::REC_PACK, id,
                    sub(ESM::fourCC("PKDT"), bytes(flags) + std::string{type, char(0xff), char(0), char(20)})
                    + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                    + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0x14u) + bytes(350u)));
            };
            SwitchFixture f(shifted, false, makePack(0xd60, 0x10000, 1) + makePack(0xd61, 0, 1)
                + makePack(0xd62, 0, 5), 3, false);
            auto& world = f.mFixture.mWorld;
            MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
            f.mFixture.mEnvironment.setMechanicsManager(mechanics);
            world.initializePhysics(new osg::Group);
            auto pack = *world.getStore().search<ESM4::AIPackage>(key(0xd60));
            pack.mTargetData.mReferenceKey = ESM::FormKey::dynamic("player", 1);
            world.getStore().getWritable<ESM4::AIPackage>().insertStatic(pack, key(0xd60));
            auto& ai = *MWMechanics::packageService(world);
            auto& scripts = *MWWorld::scriptHost(world);
            ObScript::RuntimeContext context; context.mSelf = f.mActor.getCellRef().getFormKey();
            const auto command = [&](const char* name, unsigned id) {
                return ObScript::asInteger(scripts.call(name, {}, {ObScript::ReferenceValue{key(id), {}}}, context, {}));
            };
            ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd60)));
            ASSERT_TRUE(ai.isPackageWaiting(key(0xd60))); // Authored true.
            const auto generation = ai.state(f.mActor)->mSelectionGeneration;
            EXPECT_EQ(command("StopWaiting", 0xd61), 0); // Original second command is a no-op.
            EXPECT_TRUE(ai.isPackageWaiting(key(0xd60)));
            EXPECT_EQ(command("Wait", 0xd62), 0); // Wrong package type.
            auto playerPosition = world.getPlayerPtr().getRefData().getPosition();
            playerPosition.pos[0] = 1000;
            world.getPlayerPtr().getRefData().setPosition(playerPosition);
            const auto initial = f.mActor.getRefData().getPosition().asVec3();
            for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
            EXPECT_EQ(ai.state(f.mActor)->mPhase, ESM4::PackagePhase::Wait);
            EXPECT_EQ(f.mActor.getRefData().getPosition().asVec3(), initial);
            EXPECT_EQ(command("Wait", 0xd60), 1);
            auto saved = f.capture();
            ASSERT_TRUE(saved.mPackageWaiting.at(key(0xd60)));
            ai.clear(); ai.restore(saved);
            EXPECT_TRUE(ai.isPackageWaiting(key(0xd60)));
            EXPECT_EQ(command("StopWaiting", 0xd60), 1);
            EXPECT_FALSE(ai.isPackageWaiting(key(0xd60)));
            EXPECT_EQ(command("StopWaiting", 0xd61), 0);
            saved = f.capture();
            EXPECT_FALSE(saved.mPackageWaiting.at(key(0xd60)));
            ai.restore(saved);
            EXPECT_FALSE(ai.isPackageWaiting(key(0xd60))); // False shadows authored true after restore.
            for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
            EXPECT_EQ(ai.state(f.mActor)->mDestinationPosition.asVec3(), playerPosition.asVec3());
            EXPECT_EQ(ai.state(f.mActor)->mPackage, key(0xd60));
            EXPECT_EQ(ai.state(f.mActor)->mSelectionGeneration, generation);

            // The stock EscortWaitingWave idle asks if the actor is waiting
            // before testing the package type. This follower can reach both
            // comparisons without a native procedure cursor.
            std::array<ESM4::PackageCondition, 2> wave;
            wave[0].mFunction = 111;
            wave[0].mOperator = ESM4::ConditionOperator::Equal;
            wave[0].mComparisonValue = 1;
            wave[1].mFunction = 110;
            wave[1].mOperator = ESM4::ConditionOperator::Equal;
            wave[1].mComparisonValue = 2;
            const auto waiting = std::span(wave).first(1);
            EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, waiting, {}), ESM4::ConditionResult::False);
            EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, wave, {}), ESM4::ConditionResult::False);
            ASSERT_EQ(command("Wait", 0xd60), 1);
            EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, waiting, {}), ESM4::ConditionResult::True);
            EXPECT_EQ(ai.evaluateNativeIdleConditions(f.mActor, wave, {}), ESM4::ConditionResult::False);
            ASSERT_EQ(command("StopWaiting", 0xd60), 1);

            saved = f.capture(); saved.mPackageWaiting[key(0xd62)] = true;
            EXPECT_THROW(ai.prepareRestore(saved), std::invalid_argument);
            EXPECT_FALSE(ai.isPackageWaiting(key(0xd60)));
            auto retained = ai.retainRuntime();
            ASSERT_TRUE(retained.detach());
            EXPECT_TRUE(ai.isPackageWaiting(key(0xd60))); // Detached graph sees content default.
            ASSERT_TRUE(retained.restore());
            EXPECT_FALSE(ai.isPackageWaiting(key(0xd60)));
        }
}

TEST(OblivionTutorialAction, EnableQueryDiscardsBorrowedIndexAfterBackingStorageIsReleased)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        std::vector<ESM4::RuntimeReferenceState> references(1);
        references.front().mKey = key(0xa00);
        references.front().mEnabled = false;
        const MWMechanics::OblivionSavedReferenceIndex borrowed(references);
        // Model a package action reallocating the World's saved reference
        // vector before another actor queries enable-parent state. ASan must
        // see no access to the old index's freed FormKeys.
        references.clear();
        references.shrink_to_fit();
        EXPECT_EQ(MWWorld::Game::getReferenceEnabled(world, key(0xa00), &borrowed), true);
        f.mActor.getRefData().disable();
        EXPECT_EQ(MWWorld::Game::getReferenceEnabled(world, key(0xa00), &borrowed), false);
    }
}

TEST(OblivionTutorialAction, ScopedScriptReferenceQueriesSeeFlagWritesAndNewReferences)
{
    const auto extra = cellGroup(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xe40,
        sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))))
        + cellGroup(6, 0xe40, cellGroup(9, 0xe40, record(ESM4::REC_ACHR, 0xe41,
            sub(ESM::fourCC("NAME"), bytes(0x800u))
            + sub(ESM::fourCC("DATA"), bytes(std::array<float, 6>{})))));
    SwitchFixture f(false, false, extra, 2, false);
    auto& world = f.mFixture.mWorld;
    auto& scripts = *MWWorld::scriptHost(world);
    const auto setUnconscious = [&](const ESM::FormKey& actor, bool value) {
        ObScript::RuntimeContext context;
        context.mSelf = actor;
        scripts.call("SetUnconscious", {}, {std::int64_t(value)}, context, {});
    };
    const auto resident = f.mActor.getCellRef().getFormKey();
    const auto offscreen = key(0xe41);
    setUnconscious(resident, true);
    const auto before = MWWorld::Game::captureRuntimeState(world);
    ASSERT_TRUE(std::ranges::none_of(before.mReferences,
        [&](const auto& reference) { return reference.mKey == offscreen; }));
    {
        MWWorld::OblivionScriptManager::ScopedReferenceQueries queries(scripts);
        EXPECT_TRUE(scripts.isUnconscious(resident));
        setUnconscious(resident, false);
        EXPECT_FALSE(scripts.isUnconscious(resident));

        EXPECT_FALSE(scripts.isUnconscious(offscreen));
        setUnconscious(offscreen, true);
        EXPECT_TRUE(scripts.isUnconscious(offscreen));
        EXPECT_FALSE(scripts.isUnconscious(resident));
    }
    EXPECT_TRUE(scripts.isUnconscious(offscreen));
}

TEST(OblivionEnableParent, ParentlessQueriesReadCurrentResidentFlagsAcrossLoadOrders)
{
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        SwitchFixture f(shifted);
        auto& world = f.mFixture.mWorld;
        // Exercise both actor and ordinary reference roots. Their plugin flags
        // remain enabled while the authoritative resident changes repeatedly.
        for (const auto& ptr : {f.mActor, f.mSwitch})
        {
            const auto reference = ptr.getCellRef().getFormKey();
            for (const bool enabled : {false, true, false, true})
            {
                if (enabled) ptr.getRefData().enable();
                else ptr.getRefData().disable();
                EXPECT_EQ(MWWorld::Game::getReferenceEnabled(world, reference), enabled);
            }
        }
        EXPECT_EQ(MWWorld::Game::getReferenceEnabled(world, key(0xeeee)), std::nullopt);
    }
}

TEST(OblivionTutorialAction, FollowCellContextReevaluatesAndRestoredStaleRouteKeepsMandatoryPackage)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool shifted : {false, true})
        for (const bool mandatory : {false, true})
            for (const auto restoredPhase : {std::optional<ESM4::PackagePhase>{},
                     std::optional{ESM4::PackagePhase::Path}, std::optional{ESM4::PackagePhase::Stalled}})
                for (const bool high : {false, true})
                {
                    SCOPED_TRACE(shifted);
                    SCOPED_TRACE(mandatory);
                    SCOPED_TRACE(restoredPhase ? static_cast<unsigned>(*restoredPhase) : 999u);
                    SCOPED_TRACE(high);
                    const auto follow = [](unsigned id, unsigned flags, unsigned cell) {
                        ESM4::AIPackage::CTDA condition{};
                        condition.fnIndex = 67; // GetInCell
                        condition.param1 = cell;
                        condition.compValue = 1.f;
                        return record(ESM4::REC_PACK, id,
                            sub(ESM::fourCC("PKDT"), bytes(flags)
                                + std::string{char(1), char(0xff), char(0), char(20)})
                            + sub(ESM::fourCC("PSDT"),
                                std::string{char(0xff), char(0xff), char(0), char(0xff)} + bytes(0u))
                            + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0x14u) + bytes(350u))
                            + sub(ESM::fourCC("CTDA"), bytes(condition)));
                    };
                    SwitchFixture f(shifted, false, sameCellTeleportRecords(true, true)
                        + follow(0xd60, mandatory ? 4 : 0, 0xb04) + follow(0xd61, 0, 0xd06), 10, false);
                    auto& world = f.mFixture.mWorld;
                    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
                    f.mFixture.mEnvironment.setMechanicsManager(mechanics);
                    world.initializePhysics(new osg::Group);
                    auto& store = world.getStore();
                    auto npc = *store.search<ESM4::Npc>(key(0x800));
                    npc.mAIPackageKeys = {key(0xd60), key(0xd61)};
                    store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
                    for (unsigned id : {0xd60u, 0xd61u})
                    {
                        auto pack = *store.search<ESM4::AIPackage>(key(id));
                        pack.mTargetData.mReferenceKey = ESM::FormKey::dynamic("player", 1);
                        store.getWritable<ESM4::AIPackage>().insertStatic(pack, key(id));
                    }
                    auto& ai = *MWMechanics::packageService(world);
                    ASSERT_TRUE(ai.evaluatePackage(f.mActor));
                    for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
                    ASSERT_EQ(ai.state(f.mActor)->mPackage, key(0xd60));
                    const auto generation = ai.state(f.mActor)->mSelectionGeneration;
                    const auto file = f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile;
                    auto& destination = world.getWorldModel().getCell(ESM::RefId(ESM::FormId{0xd06, file}));
                    destination.load();
                    // Use real CellStore/WorldModel transfer without a renderer.
                    f.mActor = f.mActor.getCell()->moveTo(f.mActor, &destination);
                    auto position = f.mActor.getRefData().getPosition();
                    position.pos[0] = 1024;
                    f.mActor.getRefData().setPosition(position);
                    world.getPlayer().setCell(&destination);
                    world.getPlayerPtr().getRefData().setPosition(position);
                    if (restoredPhase)
                    {
                        auto saved = f.capture();
                        auto& row = *std::find_if(saved.mActorAi.begin(), saved.mActorAi.end(),
                            [](const auto& value) { return value.mActor == key(0xa00); });
                        row.mCell = row.mLastValidCell = key(0xd06);
                        row.mLastValidPosition = position;
                        row.mPathgrid = key(0xd04); // Previous cell's consumed corridor.
                        row.mPathNode = 1;
                        row.mPhase = *restoredPhase;
                        row.mRepathAttempts = *restoredPhase == ESM4::PackagePhase::Stalled ? 8 : 0;
                        row.mInterruptionReason = *restoredPhase == ESM4::PackagePhase::Stalled
                            ? "bounded-repath-exhausted" : "";
                        ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
                    }
                    for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, high);
                    const auto* after = ai.state(f.mActor);
                    ASSERT_NE(after, nullptr);
                    EXPECT_EQ(after->mCell, key(0xd06));
                    EXPECT_EQ(after->mPackage, mandatory ? key(0xd60) : key(0xd61));
                    EXPECT_TRUE(after->mScriptPackage.isNull());
                    EXPECT_EQ(after->mTarget, ESM::FormKey::dynamic("player", 1));
                    EXPECT_NE(after->mPhase, ESM4::PackagePhase::Stalled);
                    EXPECT_TRUE(after->mInterruptionReason.empty());
                    if (mandatory) EXPECT_EQ(after->mSelectionGeneration, generation);
                    else EXPECT_GT(after->mSelectionGeneration, generation);
                }
}

TEST(OblivionTutorialAction, QuestStageCanReplaceInterruptibleTravelBeforeArrival)
{
    MWClass::ESM4Door::registerSelf();
    ESM4::AIPackage::CTDA atStage{};
    atStage.fnIndex = ESM4::FUN_GetStage;
    atStage.param1 = 0xe00;
    atStage.compValue = 30.f;
    const auto follow = record(ESM4::REC_PACK, 0xd60,
        sub(ESM::fourCC("PKDT"), bytes(0u) + std::string{1, 0, 0, 0})
        + sub(ESM::fourCC("PSDT"), std::string{char(0xff), char(0xff), 0, char(0xff)} + bytes(0u))
        + sub(ESM::fourCC("PTDT"), bytes(0u) + bytes(0x14u) + bytes(350u))
        + sub(ESM::fourCC("CTDA"), bytes(atStage)));
    for (const bool mandatory : {false, true})
    {
        SCOPED_TRACE(mandatory);
        SwitchFixture f(true, false, sameCellTeleportRecords(true, true) + follow
            + record(ESM4::REC_QUST, 0xe00, sub(ESM::fourCC("DATA"), std::string{0, 50})), 10, false);
        auto& world = f.mFixture.mWorld;
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        f.mFixture.mEnvironment.setMechanicsManager(mechanics);
        world.initializePhysics(new osg::Group);
        auto& store = world.getStore();
        auto npc = *store.search<ESM4::Npc>(key(0x800));
        npc.mAIPackageKeys = {key(0xd60), key(0xd05)};
        store.getWritable<ESM4::Npc>().insertStatic(npc, key(0x800));
        auto travel = *store.search<ESM4::AIPackage>(key(0xd05));
        if (!mandatory)
            travel.mPackageFlags = {};
        store.getWritable<ESM4::AIPackage>().insertStatic(travel, key(0xd05));
        auto& ai = *MWMechanics::packageService(world);
        auto& scripts = *MWWorld::scriptHost(world);
        scripts.setStage(key(0xe00), 25);
        ASSERT_TRUE(ai.evaluatePackage(f.mActor));
        ASSERT_EQ(ai.state(f.mActor)->mPackage, key(0xd05));
        scripts.setStage(key(0xe00), 30);
        for (int n = 0; n < 6; ++n)
            ai.update(f.mActor, .25f, true);
        EXPECT_EQ(ai.state(f.mActor)->mPackage, mandatory ? key(0xd05) : key(0xd60));
    }
}

TEST(OblivionTutorialDoor, UnavailableForeignRouteNeverDrivesTowardInteriorCoordinates)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        auto records = sameCellTeleportRecords(true, true, true);
        const auto oldOwner = sub(ESM::fourCC("XOWN"), bytes(0x800u));
        const auto ownerAt = records.find(oldOwner);
        ASSERT_NE(ownerAt, std::string::npos);
        records.replace(ownerAt, oldOwner.size(), sub(ESM::fourCC("XOWN"), bytes(0xd70u)));
        records += record(ESM4::REC_NPC_, 0xd70,
            sub(ESM::fourCC("EDID"), std::string("OtherDoorOwner\0",15)));
        const std::array<float,6> oldGoal{1280,0,0,0,0,0};
        const std::array<float,6> newGoal{0,1280,0,0,0,0};
        const auto oldGoalSub = sub(ESM::fourCC("DATA"), bytes(oldGoal));
        const auto goalAt = records.find(oldGoalSub);
        ASSERT_NE(goalAt, std::string::npos);
        records.replace(goalAt, oldGoalSub.size(), sub(ESM::fourCC("DATA"), bytes(newGoal)));
        SwitchFixture f(shifted, false, records, 9, false);
        auto& world = f.mFixture.mWorld;
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        f.mFixture.mEnvironment.setMechanicsManager(mechanics);
        world.initializePhysics(new osg::Group);
        auto& ai = *MWMechanics::packageService(world);
        ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd05)));
        for (int n = 0; n < 8; ++n) ai.update(f.mActor, .25f, true);
        const auto* state = ai.state(f.mActor);
        ASSERT_NE(state, nullptr);
        EXPECT_EQ(state->mCell, key(0xb04));
        EXPECT_EQ(state->mDestinationCell, key(0xd06));
        EXPECT_NE(state->mPhase, ESM4::PackagePhase::Complete);
        const auto& movement = f.mActor.getClass().getMovementSettings(f.mActor);
        EXPECT_FLOAT_EQ(movement.mPosition[0], 0.f);
        EXPECT_FLOAT_EQ(movement.mPosition[1], 0.f);
        EXPECT_FLOAT_EQ(movement.mPosition[2], 0.f);
        EXPECT_EQ(f.mActor.getRefData().getPosition().asVec3(), osg::Vec3f());
    }
}

TEST(OblivionTutorialDoor, DoorChainIncludesDirectedExteriorStreetBetweenTeleports)
{
    MWClass::ESM4Door::registerSelf();
    for (const bool shifted : {false, true})
        for (const auto [connected, reverse] :
            {std::pair{false, false}, std::pair{false, true}, std::pair{true, false}, std::pair{true, true}})
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(connected);
            SCOPED_TRACE(reverse);
            const auto group = [](unsigned kind, unsigned label, const std::string& data) {
                return bytes(ESM::fourCC("GRUP")) + bytes(static_cast<std::uint32_t>(20 + data.size()))
                    + bytes(label) + bytes(kind) + bytes(0u) + data;
            };
            const auto placed = [](unsigned id, unsigned base, float x, unsigned target = 0, float landing = 0) {
                auto data = sub(ESM::fourCC("NAME"), bytes(base))
                    + sub(ESM::fourCC("DATA"), bytes(std::array<float,6>{x,0,0,0,0,0}));
                if (target) data += sub(ESM::fourCC("XTEL"), bytes(target)
                    + bytes(std::array<float,6>{landing,0,0,0,0,0}));
                return record(ESM4::REC_REFR, id, data);
            };
            auto extra = sameCellTeleportRecords(true, true);
            extra += group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xd08,
                sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))));
            extra += group(6, 0xd08, group(9, 0xd08,
                placed(0xd10,0xd00,4096,0xd11,8192)
                + placed(0xd12,0xd00,5000,0xd11,8192)));
            extra += group(0, ESM4::REC_CELL, record(ESM4::REC_CELL, 0xd16,
                sub(ESM::fourCC("DATA"), bytes(std::uint16_t{ESM4::CELL_Interior}))));
            extra += group(6, 0xd16, group(9, 0xd16,
                placed(0xd11,0xd00,8192,0xd10,4096) + placed(0xd13,0xb00,8256)));
            SwitchFixture f(shifted, false, extra, 14, false);
            auto& world = f.mFixture.mWorld;
            auto& store = world.getStore();
            for (unsigned id : {0xd06u, 0xd08u})
            {
                auto cell = *store.search<ESM4::Cell>(key(id));
                cell.mCellFlags = 0;
                cell.mParent = ESM::RefId(ESM::FormId{0xd80, f.mActor.get<ESM4::Npc>()->mBase->mId.mContentFile});
                store.getWritable<ESM4::Cell>().insertStatic(cell, key(id));
            }
            auto package = *store.search<ESM4::AIPackage>(key(0xd05));
            package.mLocationData.mReferenceKey = key(0xd13);
            store.getWritable<ESM4::AIPackage>().insertStatic(package, key(0xd05));
            auto& paths = MWWorld::gamePathgrids(store);
            auto first = *store.search<ESM4::Pathgrid>(key(0xd07));
            if (connected) first.mForeign.push_back({1,0,4096,0,0});
            // A reverse-only link must not make the outward journey valid.
            ESM4::Pathgrid second{};
            second.mFormKey = key(0xd09); second.mData = 1;
            second.mNodes = {{4096,0,0,0,0,0}};
            if (reverse) second.mForeign = {{0,0,1280,0,0}};
            ESM4::Pathgrid shop{};
            shop.mFormKey = key(0xd17); shop.mData = 2;
            shop.mNodes = {{8192,0,0,1,0,0},{8256,0,0,1,0,0}};
            shop.mLinks = {{0,1},{1,0}};
            paths.registerPathgrid(first,key(0xd06));
            paths.registerPathgrid(second,key(0xd08));
            paths.registerPathgrid(shop,key(0xd16));
            paths.resolveForeignLinks(1.f);
            auto& ai = *MWMechanics::packageService(world);
            ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
            world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
            for (int i=0; i<8 && ai.state(key(0xa00))->mDoor.isNull(); ++i) ai.updateUnloaded(.25f);
            const auto* state = ai.state(key(0xa00));
            ASSERT_NE(state,nullptr);
            EXPECT_EQ(state->mDoor, connected ? key(0xd01) : ESM::FormKey{});
            EXPECT_EQ(state->mCell,key(0xb04));
            EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
            if (connected)
                for (bool enabled : {false, true})
                {
                    SCOPED_TRACE(enabled);
                    // Reuse the same service after caching the street index.
                    // Node overlays must remove and restore its directed edge.
                    ASSERT_TRUE(ai.setPathPoint(key(0xd07), 1, enabled));
                    world.getWorldModel().registerPtr(f.mActor);
                    ASSERT_TRUE(ai.addScriptPackage(f.mActor,key(0xd05)));
                    world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
                    for (int i=0; i<8 && ai.state(key(0xa00))->mDoor.isNull(); ++i) ai.updateUnloaded(.25f);
                    EXPECT_EQ(ai.state(key(0xa00))->mDoor, enabled ? key(0xd01) : ESM::FormKey{});
                    EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
                }
            if (connected)
            {
                // After the first teleport, the shop door is in another
                // exterior cell. Compare both exits there and actually finish
                // the journey, including the more distant equal-hop candidate.
                for (int i = 0; i < 512 && ai.state(key(0xa00))->mCell != key(0xd16); ++i)
                    ai.updateUnloaded(.25f);
                EXPECT_EQ(ai.state(key(0xa00))->mCell, key(0xd16));
                EXPECT_EQ(ai.state(key(0xa00))->mLastTransitionDoor, key(0xd10));
            }
        }
}

TEST(OblivionTutorialDoor, AbstractHandoffRetriesPhysicalStallWithoutReplacingIntentOrBypassingLockedDoor)
{
    MWClass::ESM4Door::registerSelf();
    for (bool shifted : {false, true})
        for (bool locked : {false, true})
            for (bool physical : {false, true})
            {
                SCOPED_TRACE(shifted);
                SCOPED_TRACE(locked);
                SCOPED_TRACE(physical);
                auto records = sameCellTeleportRecords(true, true, locked);
                if (locked)
                {
                    const auto owner = sub(ESM::fourCC("XOWN"), bytes(0x800u));
                    const auto at = records.find(owner);
                    ASSERT_NE(at, std::string::npos);
                    records.replace(at, owner.size(), sub(ESM::fourCC("XOWN"), bytes(0xd70u)));
                    records += record(ESM4::REC_NPC_, 0xd70,
                        sub(ESM::fourCC("EDID"), std::string("OtherDoorOwner\0",15)));
                }
                SwitchFixture f(shifted, false, records, locked ? 9 : 8, false);
                auto& world = f.mFixture.mWorld;
                auto& ai = *MWMechanics::packageService(world);
                ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd05)));
                auto saved = f.capture();
                auto& row = *std::find_if(saved.mActorAi.begin(), saved.mActorAi.end(),
                    [](const auto& value) { return value.mActor == key(0xa00); });
                const auto generation = row.mSelectionGeneration;
                row.mPhase = ESM4::PackagePhase::Stalled;
                row.mPathgrid = key(0xd04);
                row.mPathNode = 0;
                row.mRouteGeneration = MWWorld::gamePathgrids(world.getStore()).generation(key(0xd04));
                row.mNoProgressSeconds = 30.f;
                row.mInterruptionReason = physical ? "bounded-repath-exhausted" : "route-unavailable";
                ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
                world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
                for (int n = 0; n < 4; ++n) ai.updateUnloaded(.25f);
                const auto* after = ai.state(key(0xa00));
                ASSERT_NE(after, nullptr);
                EXPECT_EQ(after->mSelectionGeneration, generation);
                EXPECT_EQ(after->mPackage, key(0xd05));
                EXPECT_EQ(after->mScriptPackage, key(0xd05));
                EXPECT_EQ(after->mCell, key(0xb04));
                EXPECT_TRUE(f.capture().mPendingPackageDone.empty());
                if (!physical || locked)
                {
                    EXPECT_EQ(after->mPhase, ESM4::PackagePhase::Stalled);
                    EXPECT_EQ(after->mLastValidPosition.asVec3(), osg::Vec3f());
                    EXPECT_EQ(after->mInterruptionReason, "route-unavailable");
                }
                else
                {
                    EXPECT_NE(after->mPhase, ESM4::PackagePhase::Stalled);
                    EXPECT_EQ(after->mDoor, key(0xd01));
                    for (int n = 0; n < 160 && f.capture().mPendingPackageDone.empty(); ++n)
                        ai.updateUnloaded(.25f);
                    EXPECT_EQ(ai.state(key(0xa00))->mCell, key(0xd06));
                    EXPECT_EQ(ai.state(key(0xa00))->mSelectionGeneration, generation);
                    EXPECT_EQ(f.capture().mPendingPackageDone.size(), 1u);
                }
            }
}

TEST(OblivionTutorialDoor, OriginalDoorLandingIsValidatedBeforeDeferredResidentPromotion)
{
    MWClass::ESM4Door::registerSelf();
    for (bool shifted : {false, true})
        for (int variant = 0; variant < 4; ++variant)
        {
            SCOPED_TRACE(shifted);
            SCOPED_TRACE(variant);
            SwitchFixture f(shifted, false, sameCellTeleportRecords(true, true), 8, false);
            auto& world = f.mFixture.mWorld;
            MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
            f.mFixture.mEnvironment.setMechanicsManager(mechanics);
            world.initializePhysics(new osg::Group);
            auto& ai = *MWMechanics::packageService(world);
            ASSERT_TRUE(ai.addScriptPackage(f.mActor, key(0xd05)));
            world.getWorldModel().deregisterLiveCellRef(*f.mActor.mRef);
            for (int n = 0; n < 80 && ai.state(key(0xa00))->mLastTransitionDoor.isNull(); ++n)
                ai.updateUnloaded(.25f);
            ASSERT_EQ(ai.state(key(0xa00))->mLastTransitionDoor, key(0xd01));
            ASSERT_EQ(ai.state(key(0xa00))->mCell, key(0xd06));
            auto saved = f.capture();
            auto& row = *std::find_if(saved.mActorAi.begin(), saved.mActorAi.end(),
                [](const auto& value) { return value.mActor == key(0xa00); });
            const auto generation = row.mSelectionGeneration;
            const auto landing = row.mLastValidPosition.asVec3();
            if (variant == 1) row.mDoorCooldown = 0.f;
            if (variant == 2) row.mLastTransitionDoor = key(0xd02); // Reverse edge lands in the other cell.
            if (variant == 3) row.mLastValidPosition.pos[0] += 5000.f;
            world.getWorldModel().registerPtr(f.mActor); // Resident Ptr still belongs to the old room.
            ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary()));
            ai.update(f.mActor, .05f, true);
            const auto* after = ai.state(key(0xa00));
            ASSERT_NE(after, nullptr);
            EXPECT_EQ(after->mPackage, key(0xd05));
            EXPECT_EQ(after->mSelectionGeneration, generation);
            EXPECT_EQ(after->mCell, variant == 0 ? key(0xd06) : key(0xb04));
            EXPECT_EQ(after->mLastValidPosition.asVec3(), variant == 0 ? landing : osg::Vec3f());
            // Promotion is staged until the world can safely transfer CellStores.
            EXPECT_EQ(f.mActor.getRefData().getPosition().asVec3(), osg::Vec3f());
        }
}

TEST(OblivionTutorialAction, UnavailableCombatTargetResetCanBeFollowedByOrdinaryCombatCleanup)
{
    for (bool shifted : {false, true})
    {
        SCOPED_TRACE(shifted);
        SwitchFixture f(shifted);
        auto& ai = *MWMechanics::packageService(f.mFixture.mWorld);
        const auto before = *ai.state(f.mActor);
        // The optimized conditional reset used to leave the first route's
        // empty FormKey string with a null data pointer. The next ordinary
        // melee cleanup then crashed even though the actor was not fighting.
        for (int n = 0; n < 32; ++n)
        {
            ai.approachCombatTarget(f.mActor, {}, 1.f / 30.f);
            ai.clearCombatRoute(f.mActor);
        }
        EXPECT_EQ(*ai.state(f.mActor), before);
        EXPECT_NO_THROW(ESM4::RuntimeState::deserializeBinary(f.capture().serializeBinary()));
    }
}
