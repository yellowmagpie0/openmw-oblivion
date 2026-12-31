#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionworldfixture.hpp"

#include "games/oblivion/classes/esm4interactive.hpp"
#include "games/oblivion/classes/oblivionnpc.hpp"
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include "games/oblivion/mechanics/oblivioncombatmagic.hpp"
#include "games/oblivion/scripts/oblivionscriptmanager.hpp"
#include "apps/openmw/mwworld/player.hpp"

#include <games/oblivion/state/runtimestate.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadspel.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace
{
    struct EnvironmentalFireFixture : TestingOpenMW::NativeWorldFixture
    {
        const ESM::FormKey mSourceKey = ESM::FormKey::content("headless.esm", 0x981);
        const ESM::FormKey mSpellKey = ESM::FormKey::content("headless.esm", 0x983);
        MWWorld::Ptr mSource;

        EnvironmentalFireFixture()
        {
            auto& world = mWorld;
            auto& store = world.getStore();
            ESM4::RuntimeState seed;
            seed.mPlayer.mCell = ESM::FormKey::content("headless.esm", 1);
            prepareNativeSnapshotPlayer(*this, seed);
            auto& cell = world.getWorldModel().getCell(ESM::RefId(ESM::FormId{1, 0}));
            world.getPlayer().setCell(&cell);
            ESM4::RuntimeActorValues values;
            values.mActor = ESM::FormKey::dynamic("player", 1);
            values.mBase = ESM::FormKey::dynamic("player-base", 1);
            values.mOwner = ESM4::ActorValueOwner::Player;
            values.mPlayerFormValues = {{10, 0, 0, 0}};
            for (std::size_t i = 0; i < 8; ++i) values.mValues[i].mBase = 40;
            auto& combat = *MWMechanics::combatService(world);
            combat.publishPlayerValues(world.getPlayer(), values,
                MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
            ESM4::RuntimeActorLife life;
            life.mActor = values.mActor; life.mBase = values.mBase;
            combat.publishPlayerLife(world.getPlayer(), life);

            MWClass::ESM4Activator::registerSelf();
            ESM4::Activator base{};
            const auto baseKey = ESM::FormKey::content("headless.esm", 0x980);
            base.mId = {0x980, 0};
            store.getWritable<ESM4::Activator>().insertStatic(base, baseKey);
            ESM4::Reference reference{};
            reference.mId = {0x981, 0}; reference.mFormKey = mSourceKey;
            reference.mBaseObj = base.mId; reference.mBaseKey = baseKey;
            reference.mParent = cell.getCell()->getId(); reference.mParentKey = seed.mPlayer.mCell;
            store.getWritable<ESM4::Reference>().insertStatic(reference, mSourceKey);
            MWWorld::LiveCellRef<ESM4::Activator> live(reference, store.search<ESM4::Activator>(baseKey));
            mSource = MWWorld::Ptr(cell.insert(&live), &cell);
            world.getWorldModel().registerPtr(mSource);

            ESM4::EffectSetting definition{};
            definition.mId = {0x982, 0}; definition.mFormKey = ESM::FormKey::content("headless.esm", 0x982);
            definition.mEffectCode = ESM::fourCC("FIDG"); definition.mData.emplace();
            definition.mData->mFlags = 0x21001c75;
            definition.mData->mAssociatedData = 8; definition.mData->mSchool = 2;
            definition.mData->mResistanceActorValue = 61;
            store.getWritable<ESM4::EffectSetting>().insertStatic(definition, definition.mFormKey);
            ESM4::Spell spell{};
            spell.mId = {0x983, 0}; spell.mFormKey = mSpellKey; spell.mData.emplace();
            spell.mData->mType = 0; spell.mData->mFlags = 0x40;
            ESM4::SpellEffect effect;
            effect.mId = ESM::fourCC("FIDG"); effect.mMagnitude = 6; effect.mDuration = 2;
            effect.mRange = 1; effect.mActorValue = 8;
            spell.mEffects.push_back(effect);
            store.getWritable<ESM4::Spell>().insertStatic(spell, mSpellKey);
        }

        bool cast()
        {
            return MWWorld::Game::castEnvironmentalFire(mWorld, mSource, mSpellKey, ESM::FormKey::dynamic("player", 1));
        }

        std::optional<MWWorld::OblivionEnvironmentalFire> pending()
        {
            const auto state = MWWorld::Game::captureRuntimeState(mWorld);
            const auto owner = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                [&](const auto& reference) { return reference.mKey == mSourceKey; });
            if (owner == state.mReferences.end()) throw std::runtime_error("missing fixture fire source");
            return MWWorld::readOblivionEnvironmentalFire(*owner);
        }
    };
}

TEST(OblivionWorldTest, ScriptHasMagicEffectReadsAppliedEffectIdentity)
{
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    auto& combat = *MWMechanics::combatService(world);
    const auto player = ESM::FormKey::dynamic("player", 1);
    constexpr auto chameleon = ESM::fourCC("CHML");
    ESM4::EffectSetting definition{};
    definition.mId = {0x984, 0};
    definition.mFormKey = ESM::FormKey::content("headless.esm", 0x984);
    definition.mEffectCode = chameleon;
    store.getWritable<ESM4::EffectSetting>().insertStatic(definition, definition.mFormKey);
    MWWorld::OblivionScriptManager host(world, store, {"headless.esm"});
    const auto query = [&](const ESM::FormKey& actor, const ObScript::Value& effect) {
        return ObScript::asInteger(host.call("HasMagicEffect", ObScript::ReferenceValue{actor, {}}, {effect}, {}, {}));
    };
    const ObScript::ReferenceValue effect{definition.mFormKey, {}};
    auto state = *combat.findActorValues(player);
    state.mValues[46].mBase = 25;
    combat.publishPlayerValues(world.getPlayer(), state, MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
    EXPECT_EQ(query(player, effect), 0);

    state.mScrollChameleon.push_back({ESM::FormKey::content("headless.esm", 0x985),
        ESM::FormKey::content("headless.esm", 0x986)});
    combat.publishPlayerValues(world.getPlayer(), state, MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
    EXPECT_EQ(query(player, effect), 1);
    EXPECT_EQ(query(player, std::int64_t{chameleon}), 1);
    EXPECT_EQ(query(player, std::int64_t{ESM::fourCC("FIDG")}), 0);
    EXPECT_EQ(query(fixture.mSourceKey, effect), 0);
}

TEST(OblivionWorldTest, EnvironmentalFireScriptCastTicksAndExpiresWithoutActorCastingOrMagicka)
{
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& service = *MWMechanics::combatService(world);
    const float health = service.getPlayerValue(8), magicka = service.getPlayerValue(9);
    MWWorld::OblivionScriptManager host(world, world.getStore(), {"headless.esm"});
    ObScript::RuntimeContext context; context.mSelf = fixture.mSourceKey;
    const std::vector<ObScript::Value> arguments{ObScript::ReferenceValue{fixture.mSpellKey, {}},
        ObScript::ReferenceValue{ESM::FormKey::content("oblivion.esm", 0x14), {}}};
    ASSERT_NO_THROW(host.call("Cast", {}, arguments, context, {}));
    ASSERT_TRUE(fixture.pending());
    EXPECT_FLOAT_EQ(service.getPlayerValue(8), health);
    const auto before = MWWorld::Game::captureRuntimeState(world).serializeBinary();
    EXPECT_THROW(MWWorld::Game::updateEnvironmentalFire(world, -1), std::invalid_argument);
    EXPECT_THROW(MWWorld::Game::updateEnvironmentalFire(world, std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    MWWorld::Game::updateEnvironmentalFire(world, 0);
    EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), before);
    MWWorld::Game::updateEnvironmentalFire(world, .25f);
    EXPECT_NEAR(service.getPlayerValue(8), health - 1.5f, .001f);
    ASSERT_TRUE(fixture.pending());
    EXPECT_FLOAT_EQ(fixture.pending()->mElapsed, .25f);
    MWWorld::Game::updateEnvironmentalFire(world, 20); // Only the remaining 1.75 seconds are charged.
    EXPECT_NEAR(service.getPlayerValue(8), health - 12, .001f);
    EXPECT_FALSE(fixture.pending());
    MWWorld::Game::updateEnvironmentalFire(world, 20);
    EXPECT_NEAR(service.getPlayerValue(8), health - 12, .001f);
    EXPECT_FLOAT_EQ(service.getPlayerValue(9), magicka);
    EXPECT_TRUE(MWWorld::Game::captureRuntimeState(world).mNativeSpellCasts.empty());
    EXPECT_FALSE(MWWorld::Game::castEnvironmentalFire(world, world.getPlayerPtr(), fixture.mSpellKey,
        ESM::FormKey::dynamic("player", 1)));
}

TEST(OblivionWorldTest, ScriptedShrineBlessingCombinesTimedSkillAndChameleonWithRestoration)
{
    namespace AV = ESM4::AV;
    namespace Profile = ESM4::EffectProfile;
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    auto& combat = *MWMechanics::combatService(world);
    auto spell = *store.search<ESM4::Spell>(fixture.mSpellKey);
    spell.mEffects.clear();
    unsigned nextDefinition = 0x990;
    const auto addEffect = [&](std::uint32_t code, std::uint32_t flags, Profile::School school, unsigned associated,
                               unsigned av, unsigned magnitude, unsigned duration) {
        ESM4::EffectSetting definition{};
        definition.mId = {nextDefinition, 0};
        definition.mFormKey = ESM::FormKey::content("headless.esm", nextDefinition++);
        definition.mEffectCode = code;
        definition.mData.emplace();
        definition.mData->mFlags = flags;
        definition.mData->mSchool = school;
        definition.mData->mResistanceActorValue = Profile::NoResistance;
        definition.mData->mAssociatedData = associated;
        store.getWritable<ESM4::EffectSetting>().insertStatic(definition, definition.mFormKey);
        ESM4::SpellEffect effect{};
        effect.mId = code;
        effect.mActorValue = av;
        effect.mMagnitude = magnitude;
        effect.mDuration = duration;
        effect.mRange = ESM4::SpellEffect::Target;
        spell.mEffects.push_back(effect);
    };
    addEffect(ESM::fourCC("FOHE"), Profile::FortifyResource, Profile::Restoration, AV::Health, AV::Health, 15, 30);
    addEffect(ESM::fourCC("FOSK"), Profile::FortifySkill, Profile::Restoration, 0, AV::Sneak, 5, 30);
    addEffect(ESM::fourCC("CHML"), Profile::ChameleonRequired | Profile::AllowTarget,
        Profile::Illusion, AV::Chameleon, AV::Chameleon, 25, 30);
    addEffect(ESM::fourCC("REHE"), Profile::RestoreResource, Profile::Restoration, AV::Health, AV::Health, 30, 0);
    store.getWritable<ESM4::Spell>().insertStatic(spell, fixture.mSpellKey);

    const auto player = ESM::FormKey::dynamic("player", 1);
    const auto settings = MWWorld::resolveOblivionPlayerDynamicBaseSettings(store);
    const float health = combat.getPlayerValue(AV::Health);
    const float sneak = combat.getPlayerValue(AV::Sneak);
    const float magicka = combat.getPlayerValue(AV::Magicka);
    auto wounded = *combat.findActorValues(player);
    auto& woundedHealth = wounded.mValues[AV::Health];
    woundedHealth = ESM4::changeActorValueModifier(
        woundedHealth, wounded.mOwner, AV::Health, ESM4::ActorValueModifier::Damage, -20);
    combat.publishPlayerValues(world.getPlayer(), std::move(wounded), settings);

    ASSERT_TRUE(MWWorld::Game::castScriptedUtilitySpell(world, fixture.mSource, fixture.mSpellKey, world.getPlayerPtr()));
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Health), health + 15);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Sneak), sneak + 5);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Chameleon), 25);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Magicka), magicka);
    const auto& active = combat.findActorValues(player)->mTimedMagic;
    ASSERT_EQ(active.size(), 3);
    for (const auto& effect : active)
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, effect, nullptr));
    combat.advancePlayerFortifyEffects(world.getPlayer(), 31, settings);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Health), health);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Sneak), sneak);
    EXPECT_FLOAT_EQ(combat.getPlayerValue(AV::Chameleon), 0);
}

TEST(OblivionWorldTest, ScriptedImmolationStoresTimedFireOnTheCastingNpc)
{
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    auto& cell = *world.getPlayerPtr().getCell();
    const auto base = ESM::FormKey::content("headless.esm", 0x800);
    const auto caster = ESM::FormKey::content("headless.esm", 0x987);
    const auto spellKey = ESM::FormKey::content("oblivion.esm", 0x94c3e);
    MWClass::OblivionNpc::registerSelf();
    ESM4::Race race{};
    race.mId = {0x810, 0};
    race.mAttribMale = {40, 40, 40, 40, 40, 40, 40, 40};
    race.mAttribFemale = race.mAttribMale;
    store.getWritable<ESM4::Race>().insertStatic(race, ESM::FormKey::content("headless.esm", 0x810));
    auto npc = *store.search<ESM4::Npc>(base);
    npc.mRace = race.mId;
    store.getWritable<ESM4::Npc>().insertStatic(npc, base);
    ESM4::ActorCharacter placed{};
    placed.mId = {0x987, 0};
    placed.mFormKey = caster;
    placed.mBaseObj = {0x800, 0};
    placed.mBaseKey = base;
    placed.mParent = cell.getCell()->getId();
    placed.mParentKey = ESM::FormKey::content("headless.esm", 1);
    store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, caster);
    MWWorld::LiveCellRef<ESM4::Npc> live(placed, store.search<ESM4::Npc>(base));
    const MWWorld::Ptr actor(cell.insert(&live), &cell);
    world.getWorldModel().registerPtr(actor);

    ESM4::RuntimeActorValues values;
    values.mActor = caster;
    values.mBase = base;
    values.mOwner = ESM4::ActorValueOwner::NonPlayer;
    values.mValues[8].mBase = 100;
    values.mValues[61].mBase = 50;
    MWMechanics::combatService(world)->publishNonPlayerValues(actor, values);

    auto spell = *store.search<ESM4::Spell>(fixture.mSpellKey);
    spell.mId = {0x94c3e, 0};
    spell.mFormKey = spellKey;
    spell.mData->mFlags = 0x1b;
    auto& effect = spell.mEffects.front();
    effect.mRange = 0;
    effect.mMagnitude = 10000;
    effect.mDuration = 15;
    store.getWritable<ESM4::Spell>().insertStatic(spell, spellKey);

    ASSERT_TRUE(MWWorld::Game::castScriptedUtilitySpell(world, actor, spellKey, actor));
    const auto state = MWWorld::Game::captureRuntimeState(world);
    const auto owner = std::ranges::find(state.mReferences, caster, &ESM4::RuntimeReferenceState::mKey);
    ASSERT_NE(owner, state.mReferences.end());
    const auto fire = MWWorld::readOblivionEnvironmentalFire(*owner);
    ASSERT_TRUE(fire);
    const MWWorld::OblivionEnvironmentalFire expected{spellKey, 10000.f, 15.f, 0.f, {{caster, {0.5f, 0.f}}}};
    EXPECT_EQ(*fire, expected);
    EXPECT_NO_THROW(MWWorld::Game::validateEnvironmentalFire(world, state));
}

TEST(OblivionWorldTest, EnvironmentalFireRecastReplacesItsSourceAndRespectsResistanceAndGodMode)
{
    for (int fireResistance : {0, 50, 100, 150})
    {
        EnvironmentalFireFixture fixture;
        auto& world = fixture.mWorld;
        auto& service = *MWMechanics::combatService(world);
        ASSERT_TRUE(MWWorld::Game::executeActorValueCommand(world, world.getPlayerPtr(), 61, ESM4::ActorValueCommand::Set,
            ESM4::ActorValueCommandSource::Script, fireResistance));
        ASSERT_TRUE(MWWorld::Game::executeActorValueCommand(world, world.getPlayerPtr(), 64, ESM4::ActorValueCommand::Set,
            ESM4::ActorValueCommandSource::Script, 50));
        const auto health = service.getPlayerValue(8);
        ASSERT_TRUE(fixture.cast());
        MWWorld::Game::updateEnvironmentalFire(world, .5f);
        ASSERT_TRUE(fixture.cast());
        ASSERT_TRUE(fixture.pending());
        EXPECT_FLOAT_EQ(fixture.pending()->mElapsed, 0);
        MWWorld::Game::updateEnvironmentalFire(world, 2);
        EXPECT_NEAR(service.getPlayerValue(8), health - 15 * std::max(0.f, 1.f - fireResistance / 100.f) * .5f, .001f);
        EXPECT_FALSE(fixture.pending());
        ASSERT_TRUE(world.toggleGodMode());
        ASSERT_TRUE(fixture.cast());
        const auto protectedHealth = service.getPlayerValue(8);
        MWWorld::Game::updateEnvironmentalFire(world, 2);
        EXPECT_FLOAT_EQ(service.getPlayerValue(8), protectedHealth);
        EXPECT_FALSE(fixture.pending());
        EXPECT_FALSE(world.toggleGodMode());
    }
}

TEST(OblivionWorldTest, EnvironmentalFirePendingSaveResumesOnlyRemainingDamageAndRejectsInvalidOwnership)
{
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& service = *MWMechanics::combatService(world);
    const auto health = service.getPlayerValue(8);
    ASSERT_TRUE(fixture.cast());
    MWWorld::Game::updateEnvironmentalFire(world, .5f);
    const auto saved = ESM4::RuntimeState::deserializeBinary(MWWorld::Game::captureRuntimeState(world).serializeBinary());
    ASSERT_NO_THROW(MWWorld::Game::validateSaveState(world, saved));
    MWWorld::Game::updateEnvironmentalFire(world, 2);
    EXPECT_NEAR(service.getPlayerValue(8), health - 12, .001f);
    readNativeSnapshot(fixture, saved);
    ASSERT_NO_THROW(MWWorld::Game::applyRuntimeState(world));
    EXPECT_NEAR(service.getPlayerValue(8), health - 3, .001f);
    ASSERT_TRUE(fixture.pending());
    EXPECT_FLOAT_EQ(fixture.pending()->mElapsed, .5f);
    MWWorld::Game::updateEnvironmentalFire(world, 2);
    EXPECT_NEAR(service.getPlayerValue(8), health - 12, .001f);
    EXPECT_FALSE(fixture.pending());
    for (const auto& field : {"native.fire.elapsed", "native.fire.spell", "native.fire.duration"})
    {
        auto invalid = saved;
        const auto owner = std::find_if(invalid.mReferences.begin(), invalid.mReferences.end(),
            [&](const auto& reference) { return reference.mKey == fixture.mSourceKey; });
        ASSERT_NE(owner, invalid.mReferences.end());
        owner->mCustomState.erase(field);
        EXPECT_THROW(MWWorld::Game::validateSaveState(world, invalid), std::invalid_argument);
    }
    auto changed = *world.getStore().get<ESM4::Spell>().search(fixture.mSpellKey);
    changed.mEffects.front().mMagnitude = 7;
    world.getStore().getWritable<ESM4::Spell>().insertStatic(changed, fixture.mSpellKey);
    EXPECT_THROW(MWWorld::Game::validateSaveState(world, saved), std::invalid_argument);
}

TEST(OblivionWorldTest, EnvironmentalFlightRestoresItsActivatorAndWinningSpell)
{
    struct Case
    {
        std::uint32_t mCode;
        std::uint32_t mArea;
        int mResistance;
    };
    for (const auto& [code, area, resistance] : {Case{ESM::fourCC("SHDG"), 0, 68}, Case{ESM::fourCC("DGHE"), 12, 64},
             Case{ESM::fourCC("REHE"), 75, ESM4::EffectProfile::NoResistance}})
    {
        SCOPED_TRACE(code);
        EnvironmentalFireFixture fixture;
        auto& world = fixture.mWorld;
        auto& store = world.getStore();
        const auto effectKey = ESM::FormKey::content("headless.esm", 0x982);
        auto definition = *store.get<ESM4::EffectSetting>().search(effectKey);
        definition.mEffectCode = code;
        definition.mData->mResistanceActorValue = resistance;
        constexpr char model[] = "MagicEffects\\destruction.NIF";
        std::vector<std::uint8_t> data(32);
        data[30] = 0x80;
        data[31] = 0x3f;
        definition.mSubRecords = {
            {ESM::fourCC("DATA"), false, std::move(data)},
            {ESM::fourCC("MODL"), false, {std::begin(model), std::end(model)}},
        };
        if (code == ESM::fourCC("REHE"))
        {
            definition.mData->mSchool = ESM4::EffectProfile::Restoration;
            definition.mData->mFlags = ESM4::EffectProfile::RestoreResource;
        }
        store.getWritable<ESM4::EffectSetting>().insertStatic(definition, effectKey);
        auto spell = *store.get<ESM4::Spell>().search(fixture.mSpellKey);
        auto& effect = spell.mEffects.front();
        effect.mId = code;
        effect.mArea = area;
        effect.mMagnitude = 10;
        effect.mRange = 2;
        effect.mDuration = 0;
        if (code == ESM::fourCC("REHE"))
        {
            // All three resources must still resolve to one instant target spell with the same area.
            auto resource = effect;
            for (const auto other : {ESM::fourCC("RESP"), ESM::fourCC("REFA")})
            {
                resource.mId = other;
                ++resource.mActorValue;
                spell.mEffects.push_back(resource);
                definition.mEffectCode = other;
                definition.mData->mAssociatedData = resource.mActorValue;
                definition.mId = {0x980u + resource.mActorValue, 0};
                definition.mFormKey = ESM::FormKey::content("headless.esm", definition.mId.mIndex);
                store.getWritable<ESM4::EffectSetting>().insertStatic(definition, definition.mFormKey);
            }
        }
        store.getWritable<ESM4::Spell>().insertStatic(spell, fixture.mSpellKey);

        auto save = MWWorld::Game::captureRuntimeState(world);
        ESM4::MagicProjectileState flight;
        flight.mCaster = fixture.mSourceKey;
        flight.mSource = fixture.mSpellKey;
        flight.mCell = save.mPlayer.mCell;
        flight.mEffectCode = code;
        flight.mMagnitude = 10;
        flight.mVelocity = {0, 1000, 0};
        flight.mMaximumDistance = 10000;
        flight.mModel = model;
        save.mNativeMagicProjectiles.emplace(1, flight);
        save.mNextMagicProjectile = 2;
        const auto restored = ESM4::RuntimeState::deserializeBinary(save.serializeBinary());
        EXPECT_NO_THROW(MWWorld::Game::validateSaveState(world, restored));

        ++save.mNativeMagicProjectiles.at(1).mMagnitude;
        EXPECT_THROW(MWWorld::Game::validateSaveState(world, save), std::invalid_argument);

        if (area)
        {
            spell.mEffects.front().mArea = 0;
            store.getWritable<ESM4::Spell>().insertStatic(spell, fixture.mSpellKey);
            EXPECT_THROW(MWWorld::Game::validateSaveState(world, restored), std::invalid_argument);
        }
    }
}

TEST(OblivionWorldTest, EnvironmentalFireLethalTickKeepsEnvironmentalDeathOwnershipAndCannotReplay)
{
    EnvironmentalFireFixture fixture;
    auto& world = fixture.mWorld;
    auto& service = *MWMechanics::combatService(world);
    const auto settings = MWWorld::resolveOblivionPlayerDynamicBaseSettings(world.getStore());
    service.changePlayerHealth(world.getPlayer(), 5 - service.getPlayerValue(8), {}, false, {}, settings);
    ASSERT_TRUE(fixture.cast());
    MWWorld::Game::updateEnvironmentalFire(world, 1);
    const auto* life = service.findActorLife(ESM::FormKey::dynamic("player", 1));
    ASSERT_NE(life, nullptr);
    EXPECT_EQ(life->mPhase, ESM4::ActorLifePhase::Dead);
    EXPECT_TRUE(life->mKiller.isNull());
    EXPECT_FALSE(fixture.pending());
    const auto saved = MWWorld::Game::captureRuntimeState(world).serializeBinary();
    MWWorld::Game::updateEnvironmentalFire(world, 10);
    EXPECT_EQ(MWWorld::Game::captureRuntimeState(world).serializeBinary(), saved);
}
