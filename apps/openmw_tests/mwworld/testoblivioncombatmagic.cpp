#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/script.hpp>
#include <games/oblivion/mechanics/combatprojection.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include "apps/openmw/mwworld/esmstore.hpp"
#include <apps/openmw/mwclass/book.hpp>
#include <apps/openmw/mwclass/npc.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/esm3/loadbook.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm3/npcstate.hpp>
#include <components/esm3/readerscache.hpp>
#include "games/oblivion/mechanics/oblivioncombatmagic.hpp"
#include <games/oblivion/ui/effecttext.hpp>
#include <games/oblivion/ui/activeeffects.hpp>
#include <games/oblivion/ui/nightvision.hpp>
#include <games/oblivion/ui/liveeffects.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <components/esm3/loadmgef.hpp>
#include "games/oblivion/mechanics/oblivionmagiccaster.hpp"
#include "games/oblivion/world/magicitems.hpp"
#include <games/oblivion/mechanics/spellrules.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/classprojection.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include "games/oblivion/classes/oblivionmiscconsumables.hpp"

#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadmisc.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>
#include "oblivionworldfixture.hpp"
#include <limits>
#include <components/loadinglistener/loadinglistener.hpp>

#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <sstream>
#include <vector>

namespace
{
    template <class T> std::string bytes(const T& value)
    {
        return {reinterpret_cast<const char*>(&value), sizeof(value)};
    }

    std::string sub(std::uint32_t tag, const std::string& data)
    {
        return bytes(tag) + bytes(static_cast<std::uint16_t>(data.size())) + data;
    }

    std::string record(std::uint32_t tag, std::uint32_t id, const std::string& data, bool deleted = false)
    {
        return bytes(tag) + bytes(static_cast<std::uint32_t>(data.size()))
            + bytes(deleted ? std::uint32_t(ESM4::Rec_Deleted) : 0u) + bytes(id) + bytes(0u) + data;
    }

    std::string effect(std::uint32_t id = 0x1887, std::uint32_t flags = 0x01000d73, std::int32_t resistance = 66)
    {
        const auto data = bytes(flags) + bytes(475.f) + bytes(48u) + bytes(3u) + bytes(resistance)
            + std::string(44, '\0'); // Full64-byte TES4 DATA; presentation/counter tail irrelevant to this query.
        return record(ESM4::REC_MGEF, id, sub(ESM::fourCC("EDID"), std::string("PARA\0", 5))
            + sub(ESM::fourCC("DATA"), data));
    }

    std::string spell(std::uint32_t duration = 10)
    {
        const auto spit = bytes(0u) + bytes(0u) + bytes(0u) + std::string("\1\0\0\0", 4);
        const auto efit = bytes(ESM::fourCC("PARA")) + bytes(0u) + bytes(0u) + bytes(duration) + bytes(0u) + bytes(48u);
        return record(ESM4::REC_SPEL, 0x137, sub(ESM::fourCC("SPIT"), spit)
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("PARA"))) + sub(ESM::fourCC("EFIT"), efit));
    }

    TEST(OblivionCombatMagic, CompiledSelfGreaterPowerAdmitsAndRestoresItsTimedEffect)
    {
        ESM4::ScriptHeader header{};
        header.type = 0x100;
        const auto scriptRecord = record(ESM4::REC_SCPT, 0x981,
            sub(ESM::fourCC("EDID"), std::string("TimedPowerTest\0", 15))
            + sub(ESM::fourCC("SCHR"), bytes(header))
            + sub(ESM::fourCC("SCTX"), "scn TimedPowerTest\n"
                "Begin ScriptEffectStart\nAddSpell TestWeatherBuff\nEnd\n"
                "Begin ScriptEffectUpdate\nEnd\n"
                "Begin ScriptEffectFinish\nRemoveSpell TestWeatherBuff\nEnd\n"));
        const auto restoreHealth = bytes(ESM::fourCC("REHE"));
        const auto buffRecord = record(ESM4::REC_SPEL, 0x983,
            sub(ESM::fourCC("EDID"), std::string("TestWeatherBuff\0", 16))
            + sub(ESM::fourCC("SPIT"), bytes(4u) + bytes(0u) + bytes(0u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), restoreHealth)
            + sub(ESM::fourCC("EFIT"), restoreHealth + bytes(10u) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(8u)));
        TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, scriptRecord + buffRecord, 2);
        auto& world = fixture.mWorld;
        auto& store = world.getStore();
        MWClass::Npc::registerSelf();
        world.setupPlayer();
        ESM4::Npc native{};
        native.mId = {7, 1};
        native.mFormKey = ESM::FormKey::content("Oblivion.esm", 7);
        native.mIsTES4 = true;
        native.mBaseConfig.tes4.levelOrOffset = 1;
        native.mData.health = 100;
        native.mData.attribs = {40, 40, 40, 40, 40, 40, 40, 40};
        store.getWritable<ESM4::Npc>().insertStatic(native, native.mFormKey);
        ASSERT_TRUE(MWWorld::Game::initializePlayerActor(world));
        auto* scripts = MWWorld::scriptHost(world);
        ASSERT_NE(scripts, nullptr);

        ESM4::Spell power{};
        power.mId = {0x982, 0};
        power.mFormKey = ESM::FormKey::content("headless.esm", 0x982);
        power.mData = ESM4::SpellData{ESM4::SpellData::Power, 0, 0, 0, {}};
        ESM4::SpellScriptEffect script{};
        script.mScript = ESM::FormKey::content("headless.esm", 0x981);
        power.mEffects = {{ESM::fourCC("SEFF"), 0, 0, 15, 0, 8, script}};
        store.getWritable<ESM4::Spell>().insertStatic(power, power.mFormKey);

        const auto cast = MWMechanics::resolvePlayerSpellCast(world, power.mFormKey);
        ASSERT_TRUE(cast);
        EXPECT_EQ(cast->mPower, MWMechanics::PlayerSpellCast::Power::Timed);
        EXPECT_EQ(cast->mCost, 0.f);
        EXPECT_FALSE(cast->mAimed);
        EXPECT_FALSE(cast->mTouch);

        const auto* effect = MWWorld::resolveOblivionScriptedGreaterPower(power, scripts);
        ASSERT_EQ(effect, &power.mEffects.front());
        scripts->dispatchSelfEffect(power.mFormKey, *effect);
        ESM4::RuntimeState saved;
        saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        const auto* values = MWMechanics::combatService(world)->findActorValues(saved.mPlayer.mReference);
        ASSERT_NE(values, nullptr);
        ASSERT_EQ(values->mTimedMagic.size(), 1u);
        const auto& buff = values->mTimedMagic.front();
        EXPECT_EQ(buff.mSource, ESM::FormKey::content("headless.esm", 0x983));
        EXPECT_EQ(buff.mMagnitude, 10.f);
        const std::array<std::uint32_t, 1> durations{15};
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, buff, nullptr, durations));
        EXPECT_THROW(MWWorld::validatePlayerMagic(store, buff, nullptr), std::invalid_argument);
        scripts->capture(saved);
        ASSERT_EQ(saved.mScriptInstances.size(), 1u);
        ASSERT_TRUE(saved.mScriptInstances.front().mTimedEffect);
        EXPECT_EQ(saved.mScriptInstances.front().mTimedEffect->mRemainingSeconds, 15);
        EXPECT_NO_THROW(scripts->restore(saved));
        saved.mScriptInstances.front().mTimedEffect->mRemainingSeconds = 16;
        EXPECT_THROW(scripts->restore(saved), std::invalid_argument);
    }

    struct Fixture
    {
        MWWorld::ESMStore mStore;
        Loading::Listener mListener;
        // A preceding file shifts the resolved base index;000137 is a stable
        // Oblivion.esm key, not resolved index0 or any spell with that local ID.
        const std::map<std::string, int> mIndices{{"prefix.esm", 0}, {"oblivion.esm", 1},
            {"patch.esp", 2}, {"other.esm", 3}, {"final.esp", 4}};

        void load(const std::string& name, const std::vector<std::string>& masters,
            const std::vector<std::string>& records)
        {
            auto header = sub(ESM::fourCC("HEDR"), bytes(1.f)
                + bytes(static_cast<std::uint32_t>(records.size())) + bytes(0x2000u));
            for (const auto& master : masters)
                header += sub(ESM::fourCC("MAST"), master + '\0')
                    + sub(ESM::fourCC("DATA"), std::string(8, '\0'));
            auto data = record(ESM4::REC_TES4, 0, header);
            for (const auto& item : records)
                data += item;
            auto stream = std::make_unique<std::stringstream>(data, std::ios::in | std::ios::binary);
            ESM4::Reader reader(std::move(stream), name, nullptr, nullptr, true);
            reader.setModIndex(mIndices.at(name));
            reader.updateModIndices(mIndices);
            mStore.loadESM4(reader, &mListener);
        }

        bool supported() const { return MWWorld::supportsOblivionDefaultCombatParalysis(mStore); }
    };
}

TEST(OblivionReadiedMagic, RankAndAvailableMagickaAreIndependentOfMenuRounding)
{
    using Cast = MWMechanics::PlayerSpellCast;
    using Result = Cast::Result;
    Cast spell;
    spell.mCost = 18.5f;
    spell.mRank = 2;
    spell.mSkill = ESM4::AV::Alteration;
    EXPECT_EQ(spell.requiredSkill(), 50u);
    EXPECT_EQ(spell.check(49, 80, false, true, false), Result::Skill);
    EXPECT_EQ(spell.check(50, 18, false, true, false), Result::Magicka);
    EXPECT_EQ(spell.check(50, 18.5f, false, true, false), Result::Ready);
    EXPECT_EQ(spell.check(50, 0, false, true, true), Result::Ready);
    EXPECT_EQ(spell.check(49, 0, false, true, true), Result::Skill);
    EXPECT_EQ(spell.check(50, 80, true, true, true), Result::Silenced);
    spell.mRank = 5;
    EXPECT_EQ(spell.check(150, 80, false, true, false), Result::Skill);
}

TEST(OblivionReadiedMagic, SpentPowersAndSilenceUpdateWithoutReselecting)
{
    using Cast = MWMechanics::PlayerSpellCast;
    using Result = Cast::Result;
    Cast power;
    power.mPower = Cast::Power::Voice;
    EXPECT_EQ(power.check(0, 0, false, true, false), Result::Ready);
    EXPECT_EQ(power.check(0, 0, false, false, true), Result::PowerUsed);
    EXPECT_EQ(power.check(0, 0, true, false, false), Result::Silenced);
    EXPECT_EQ(power.check(0, 0, true, true, false), Result::Silenced);
    EXPECT_EQ(power.check(0, 0, false, true, false), Result::Ready);
}

TEST(OblivionReadiedMagic, TimedPowersCheckEveryEffectBeforeAdmission)
{
    Fixture fixture;
    ESM4::Spell power{};
    power.mData = ESM4::SpellData{ESM4::SpellData::LesserPower, 5, 4};
    power.mEffects = {{ESM::fourCC("NEYE"), 0, 0, 30, ESM4::SpellEffect::Self, 8, {}},
        {ESM::fourCC("DTCT"), 100, 0, 30, ESM4::SpellEffect::Self, 8, {}}};
    EXPECT_TRUE(MWWorld::supportsPlayerTimedPower(power));
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, power, {}, 50).mCost, 5.f);
    power.mData->mType = ESM4::SpellData::Power;
    EXPECT_FALSE(MWWorld::supportsPlayerTimedPower(power));
    power.mData->mCost = 0;
    EXPECT_TRUE(MWWorld::supportsPlayerTimedPower(power));
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, power, {}, 50).mCost, 0.f);
    power.mEffects.back().mRange = ESM4::SpellEffect::Touch;
    EXPECT_TRUE(MWWorld::supportsPlayerTimedPower(power));
    power.mEffects.back().mArea = 10;
    EXPECT_FALSE(MWWorld::supportsPlayerTimedPower(power));
    power.mEffects.back().mArea = 0;
    power.mEffects.back().mRange = ESM4::SpellEffect::Target;
    EXPECT_FALSE(MWWorld::supportsPlayerTimedPower(power));
    EXPECT_FALSE(MWWorld::supportsPlayerPowerCast(fixture.mStore, power));
    power.mEffects.back().mRange = ESM4::SpellEffect::Self;
    power.mEffects.back().mScriptEffect.emplace();
    EXPECT_FALSE(MWWorld::supportsPlayerTimedPower(power));
    EXPECT_FALSE(MWWorld::supportsPlayerPowerCast(fixture.mStore, power));
    power.mEffects.clear();
    EXPECT_FALSE(MWWorld::supportsPlayerTimedPower(power));
}

TEST(OblivionCombatMagicStore, SelectsStableDefaultSpellAndWinningOverridesThroughActualRecordLoading)
{
    Fixture fixture;
    EXPECT_FALSE(fixture.supported()); // Do not invent a missing winning MGEF.
    fixture.load("oblivion.esm", {}, {effect()});
    EXPECT_TRUE(fixture.supported()); // No000137 selects the native fallback.
    fixture.load("other.esm", {}, {spell(99)});
    EXPECT_TRUE(fixture.supported()); // Same local ID in another plugin is unrelated.
    const auto before = fixture.mStore.getFormKeyIndex().serialize();
    EXPECT_TRUE(fixture.supported());
    EXPECT_EQ(fixture.mStore.getFormKeyIndex().serialize(), before);
}

TEST(OblivionCombatMagicStore, AuthoredDefaultSpellUsesWinningOverrides)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect(), spell()});
    EXPECT_TRUE(fixture.supported());
    fixture.load("patch.esp", {"oblivion.esm"}, {spell(11)});
    EXPECT_FALSE(fixture.supported()); // Winning authored default cannot silently use duration10.
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {spell()});
    EXPECT_TRUE(fixture.supported());
    const auto before = fixture.mStore.getFormKeyIndex().serialize();
    EXPECT_TRUE(fixture.supported());
    EXPECT_EQ(fixture.mStore.getFormKeyIndex().serialize(), before);
}

TEST(OblivionCombatMagicStore, DeletedDefaultSpellUsesFallbackButDeletedParalysisDefinitionStaysUnsupported)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect(), spell(11)});
    EXPECT_FALSE(fixture.supported());
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_SPEL, 0x137, {}, true)});
    EXPECT_TRUE(fixture.supported());
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {record(ESM4::REC_MGEF, 0x1887, {}, true)});
    EXPECT_FALSE(fixture.supported());
}

TEST(OblivionCombatMagicStore, ResolvesWinningEffectPropertiesAndRejectsAmbiguousCodes)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect()});
    EXPECT_TRUE(fixture.supported());
    fixture.load("patch.esp", {"oblivion.esm"}, {effect(0x1887, 0x01000d73, 64)});
    EXPECT_FALSE(fixture.supported());
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {effect()});
    EXPECT_TRUE(fixture.supported());
    fixture.load("other.esm", {}, {effect(0x800)});
    EXPECT_FALSE(fixture.supported()); // Different winning keys with PARA code are ambiguous.
}

TEST(OblivionCombatMagicStore, OtherDefaultFormTypeUsesOriginalSpellItemCastFallback)
{
    Fixture fixture;
    const auto gmst = record(ESM4::REC_GMST, 0x137,
        sub(ESM::fourCC("EDID"), std::string("iTest\0", 6)) + sub(ESM::fourCC("DATA"), bytes(1u)));
    fixture.load("oblivion.esm", {}, {effect(), gmst});
    EXPECT_TRUE(fixture.supported());
}

namespace
{
    std::string healingEffect()
    {
        const auto data = bytes(0x01000870u) + bytes(10.f) + bytes(8u) + bytes(5u) + bytes(-1)
            + std::string(44, '\0');
        return record(ESM4::REC_MGEF, 0x188c,
            sub(ESM::fourCC("EDID"), std::string("REHE\0", 5))
            + sub(ESM::fourCC("FULL"), std::string("Restore Health\0", 15))
            + sub(ESM::fourCC("ICON"), std::string("magic\\restorehealth.dds\0", 24))
            + sub(ESM::fourCC("DATA"), data));
    }

    std::string healingSpell(std::uint8_t flags = 0)
    {
        const auto spit = bytes(0u) + bytes(24u) + bytes(0u) + bytes(flags) + std::string(3, '\0');
        const auto efit = bytes(ESM::fourCC("REHE")) + bytes(8u) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(8u);
        return record(ESM4::REC_SPEL, 0x136, sub(ESM::fourCC("SPIT"), spit)
            + sub(ESM::fourCC("FULL"), std::string("Heal Minor Wounds\0", 18))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REHE"))) + sub(ESM::fourCC("EFIT"), efit));
    }

    std::string floatSetting(std::uint32_t id, const std::string& name, float value)
    {
        return record(ESM4::REC_GMST, id,
            sub(ESM::fourCC("EDID"), name + '\0') + sub(ESM::fourCC("DATA"), bytes(value)));
    }

    std::string effectSetting(std::uint32_t id, const std::string& name, const std::string& value)
    {
        return record(ESM4::REC_GMST, id,
            sub(ESM::fourCC("EDID"), name + '\0') + sub(ESM::fourCC("DATA"), value + '\0'));
    }

    MWWorld::OblivionSpellPresentation describeHealing(const Fixture& fixture)
    {
        const auto* value = fixture.mStore.get<ESM4::Spell>().search(ESM::FormId{0x136, 1});
        if (!value) throw std::runtime_error("missing fixture spell");
        return MWWorld::describeOblivionSpell(fixture.mStore, *value, {5, 5, 5, 5, 5, 5}, 50);
    }
}

TEST(OblivionCombatMagicStore, DescribesLegacyPoisonAndMixedPotionsWithTheLoadedEffectTerms)
{
    Fixture fixture;
    const auto data = bytes(0x01000871u) + bytes(12.f) + bytes(8u) + bytes(2u) + bytes(-1) + std::string(44, '\0');
    fixture.load("oblivion.esm", {}, { healingEffect(),
        record(ESM4::REC_MGEF, 0x188d, sub(ESM::fourCC("EDID"), std::string("DGHE\0", 5))
            + sub(ESM::fourCC("FULL"), std::string("Harm\0", 5)) + sub(ESM::fourCC("DATA"), data)) });
    Oblivion::Ui::EffectLabels labels;
    labels.mRanges[ESM4::SpellEffect::Self] = "Drinker";
    labels.mOn = "on";
    labels.mFor = "for";
    labels.mPoints = { "point", "points" };
    labels.mSeconds[1] = "seconds";
    ESM::EffectList old;
    old.populate({ { ESM::MagicEffect::DamageHealth, {}, {}, 0, 0, 5, 1, 1 } });
    auto effects = ESM4::readCraftedEffects(old);
    ASSERT_EQ(effects.size(), 1u);
    EXPECT_EQ(labels.describePotion(fixture.mStore, effects), "Harm 1 point for 5 seconds");
    effects.push_back({ ESM::fourCC("REHE"), 3, 0, 0, ESM4::SpellEffect::Self, ESM4::AV::Health, {} });
    const auto restored = ESM4::readCraftedEffects(ESM4::storeCraftedEffects(effects));
    EXPECT_EQ(labels.describePotion(fixture.mStore, restored),
        "Harm 1 point for 5 seconds on Drinker\nRestore Health 3 points on Drinker");
}

TEST(OblivionCombatMagicStore, ScriptedPotionUsesNamedDurationRangeAndPerEffectPrice)
{
    Fixture fixture;
    const auto data = bytes(0x2170u) + bytes(0.f) + bytes(8u) + bytes(5u) + bytes(-1) + std::string(44, '\0');
    fixture.load("oblivion.esm", {}, { healingEffect(),
        record(ESM4::REC_MGEF, 0x188d, sub(ESM::fourCC("EDID"), std::string("SEFF\0", 5))
            + sub(ESM::fourCC("DATA"), data)) });
    Oblivion::Ui::EffectLabels labels;
    labels.mRanges[ESM4::SpellEffect::Self] = "Drinker";
    labels.mOn = "on";
    labels.mFor = "for";
    labels.mPoints[0] = "point";
    labels.mSeconds[0] = "second";
    ESM4::SpellScriptEffect script{};
    script.mName = "Dose";
    std::vector<ESM4::SpellEffect> effects{
        { ESM::fourCC("SEFF"), 0, 0, 0, ESM4::SpellEffect::Self, ESM4::AV::Health, script } };
    EXPECT_EQ(labels.describePotion(fixture.mStore, effects), "Dose on Drinker");
    EXPECT_FLOAT_EQ(MWWorld::oblivionMagicItemBaseCost(fixture.mStore, effects, 99.f), 1.f);
    effects.front().mDuration = 1;
    effects.insert(effects.begin(), { ESM::fourCC("REHE"), 1, 0, 0, ESM4::SpellEffect::Self, ESM4::AV::Health, {} });
    EXPECT_EQ(labels.describePotion(fixture.mStore, effects),
        "Restore Health 1 point on Drinker\nDose for 1 second on Drinker");
    EXPECT_FLOAT_EQ(MWWorld::oblivionMagicItemBaseCost(fixture.mStore, effects, 99.f), 2.f);
    effects.back().mId = ESM::fourCC("REHE");
    EXPECT_FLOAT_EQ(MWWorld::oblivionMagicItemBaseCost(fixture.mStore, effects, 99.f), 99.f);
}

TEST(OblivionCombatMagicStore, ActiveAttributesGroupBeforeSubsequentEffectsFromTheSamePower)
{
    std::vector<ESM4::SpellEffect> effects;
    for (auto attribute : { ESM4::AV::Agility, ESM4::AV::Strength, ESM4::AV::Speed, ESM4::AV::Endurance })
        effects.push_back({ ESM::fourCC("FOAT"), 50, 0, 60, 0, attribute, {} });
    effects.push_back({ ESM::fourCC("FOHE"), 25, 0, 60, 0, ESM4::AV::Health, {} });
    Oblivion::Ui::orderActiveEffects(effects);
    EXPECT_EQ(effects[0].mActorValue, ESM4::AV::Endurance);
    EXPECT_EQ(effects[1].mActorValue, ESM4::AV::Speed);
    EXPECT_EQ(effects[2].mActorValue, ESM4::AV::Strength);
    EXPECT_EQ(effects[3].mActorValue, ESM4::AV::Agility);
    EXPECT_EQ(effects[4].mActorValue, ESM4::AV::Health);
}

TEST(OblivionCombatMagicStore, ActiveEffectsKeepAllSourcesAndSeparateAttributesAndBinaryEffects)
{
    using namespace Oblivion::Ui;
    std::vector<ActiveEffect> rows;
    ESM4::SpellEffect fortify{ ESM::fourCC("FOAT"), 10, 0, 0, 0, ESM4::AV::Endurance, {} };
    addActiveEffect(rows, fortify, 0, "Fortify Endurance", "icon", "Ability", "Warrior Birthsign");
    fortify.mMagnitude = 50;
    addActiveEffect(rows, fortify, 0, "Fortify Endurance", "icon", "Power", "Adrenaline Rush");
    ASSERT_EQ(rows.size(), 1);
    EXPECT_EQ(rows.front().mTotal, 60);
    ASSERT_EQ(rows.front().mSources.size(), 2);
    EXPECT_EQ(rows.front().mSources[0].mText, "Ability: Warrior Birthsign (10)");
    EXPECT_EQ(rows.front().mSources[1].mText, "Power: Adrenaline Rush (50)");
    fortify.mActorValue = ESM4::AV::Strength;
    addActiveEffect(rows, fortify, 0, "Fortify Strength", "icon", "Power", "Adrenaline Rush");
    ASSERT_EQ(rows.size(), 2);
    EXPECT_EQ(rows.back().mTotal, 50);
    ESM4::SpellEffect sight{ ESM::fourCC("NEYE"), 1, 0, 30, 0, 41, {} };
    addActiveEffect(rows, sight, ESM4::EffectProfile::NoMagnitude, "Night-Eye", {}, "Lesser Power", "Hunter's Sight");
    ASSERT_EQ(rows.size(), 3);
    EXPECT_FALSE(rows.back().mTotal);
    EXPECT_EQ(rows.back().mSources.front().mText, "Lesser Power: Hunter's Sight");
    for (int i = 0; i < 2; ++i)
        addActiveEffect(rows, fortify, 0, "Fortify Strength", "icon", {}, "Brew");
    ASSERT_EQ(rows.size(), 3);
    EXPECT_EQ(rows[1].mTotal, 150);
    EXPECT_EQ(rows[1].mSources.size(), 3);
    EXPECT_EQ(rows[1].mSources.back().mText, "Brew (50)");
}

TEST(OblivionCombatMagicStore, ZeroPointWortcraftRetainsTheTotalAndSourceAmount)
{
    using namespace Oblivion::Ui;
    std::vector<ActiveEffect> rows;
    ESM4::SpellEffect entry{ ESM::fourCC("REAT"), 0, 0, 1, 0, ESM4::AV::Intelligence, {} };
    addActiveEffect(rows, entry, 0, "Restore Intelligence", {}, "Wortcraft", "Wisp Core");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows.front().mTotal, 0);
    EXPECT_EQ(rows.front().mSources.front().mText, "Wortcraft: Wisp Core (0)");
    entry.mMagnitude = 1;
    addActiveEffect(rows, entry, 0, "Restore Intelligence", {}, "Wortcraft", "Wisp Core");
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows.front().mTotal, 1);
    EXPECT_EQ(rows.front().mSources.size(), 2u);
}

TEST(OblivionCombatMagicStore, ActivePopupUsesNativeQuantityOrderAndAllowsAnUnnamedScrollEnchantment)
{
    using namespace Oblivion::Ui;
    std::vector<ActiveEffect> rows;
    const auto add = [&](unsigned magnitude, unsigned duration, std::string_view type, std::string_view name) {
        ESM4::SpellEffect effect{ ESM::fourCC("FOHE"), magnitude, 0, duration, 0, ESM4::AV::Health, {} };
        addActiveEffect(rows, effect, 0, "Fortify Health", {}, type, name);
    };
    add(5, 0, "Enchantment", "Ring");
    add(50, 60, "Potion", "Strong");
    add(10, 60, "Potion", "Weak");
    add(30, 60, "Potion", "Regular");
    ASSERT_EQ(rows.size(), 1);
    EXPECT_EQ(rows[0].mTotal, 95);
    add(5, 1, "Wortcraft", "Mutton");
    add(60, 60, "Enchantment", {});
    const auto& sources = rows[0].mSources;
    ASSERT_EQ(sources.size(), 6);
    EXPECT_EQ(sources[0].mText, "Potion: Weak (10)");
    EXPECT_EQ(sources[1].mText, "Potion: Regular (30)");
    EXPECT_EQ(sources[2].mText, "Enchantment: Ring (5)");
    EXPECT_EQ(sources[3].mText, "Wortcraft: Mutton (5)");
    EXPECT_EQ(sources[4].mText, "Potion: Strong (50)");
    EXPECT_EQ(sources[5].mText, "Enchantment:  (60)");
    EXPECT_EQ(rows[0].mTotal, 160);
}

TEST(OblivionCombatMagicStore, HudSlotsStayStillAcrossFramesWithDifferentEffectDurations)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    const auto mead = ESM::FormKey::content("oblivion.esm", 0x7fc0f);
    const auto wine = ESM::FormKey::content("oblivion.esm", 0x185dcd);
    constexpr auto drain = ESM::fourCC("DRAT");
    constexpr auto eye = ESM::fourCC("NEYE");
    ESM4::EffectSetting destruction{}, illusion{};
    destruction.mData.emplace().mSchool = 2;
    illusion.mData.emplace().mSchool = 3;
    const auto order = [&](const LiveEffect& effect) {
        return activeEffectKey(0, effect.mCode == eye ? &illusion : &destruction, effect.mMagnitude, effect.mDuration);
    };
    for (const float elapsed : { .02f, .033f, .167f, .4f, 1.124f, 3.678f, 45.001f, 59.997f })
    {
        SCOPED_TRACE(elapsed);
        ESM4::RuntimeActorValues actor;
        actor.mPotionAttributeEffects.push_back(
            { mead, 60, elapsed, { { AV::Intelligence, -1 }, { AV::Willpower, -1 } } });
        actor.mTimedMagic = {
            { wine, ESM4::MagicOrigin::Potion, 1, eye, AV::NightEyeBonus, 1, 240, elapsed },
            { wine, ESM4::MagicOrigin::Potion, 1, drain, AV::Agility, 10, 120, elapsed },
            { wine, ESM4::MagicOrigin::Potion, 1, drain, AV::Intelligence, 10, 120, elapsed },
        };
        std::array<LiveSource, 2> sources;
        visitActorEffects(actor, [&](const auto& key, const LiveEffect& line, bool = false) {
            sources[key == mead ? 0 : 1].mEffects.push_back(line);
        });
        const auto clocks = effectClocks(sources, order);
        ASSERT_EQ(clocks.size(), 4);
        for (const auto& clock : clocks)
            EXPECT_EQ(clock.mAge, elapsed);
        EXPECT_EQ(clocks[0].mActorValue, AV::Intelligence);
        EXPECT_EQ(clocks[0].mTimer.mDuration, 120);
        EXPECT_EQ(clocks[1].mActorValue, AV::Willpower);
        EXPECT_EQ(clocks[2].mActorValue, AV::Agility);
        EXPECT_EQ(clocks[3].mActorValue, AV::NightEyeBonus);
    }
}

TEST(OblivionCombatMagicStore, HudOrdersEachDrinkSeparatelyBySchoolAndBaseEffectName)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    constexpr auto health = ESM::fourCC("FOHE");
    constexpr auto drain = ESM::fourCC("DRAT");
    constexpr auto breath = ESM::fourCC("WABR");
    constexpr auto feather = ESM::fourCC("FTHR");
    std::map<unsigned, ESM4::EffectSetting> definitions;
    definitions[health].mData.emplace().mSchool = 5;
    definitions[drain].mData.emplace().mSchool = 2;
    definitions[breath].mData.emplace().mSchool = 0;
    definitions[feather].mData.emplace().mSchool = 0;
    definitions[breath].mFullName = "Water Breathing";
    definitions[feather].mFullName = "Feather";
    std::array<LiveSource, 3> sources;
    // Bernice's Roofwater Wine. All three effects have the same duration.
    sources[0].mEffects = { { health, AV::Health, 12, 120, 120 }, { drain, AV::Agility, 5, 120, 120 },
        { drain, AV::Intelligence, 5, 120, 120 } };
    sources[1].mEffects = { { drain, AV::Willpower, 1, 60, 60 } };
    sources[2].mEffects = { { breath, AV::WaterBreathing, 1, 30, 30 }, { feather, AV::Encumbrance, 5, 30, 30 } };
    const auto clocks = effectClocks(sources, [&](const LiveEffect& effect) {
        return activeEffectKey(0, &definitions.at(effect.mCode), effect.mMagnitude, effect.mDuration);
    });
    ASSERT_EQ(clocks.size(), 6);
    EXPECT_EQ(clocks[0].mCode, drain);
    EXPECT_EQ(clocks[1].mCode, drain);
    EXPECT_EQ(clocks[2].mCode, health);
    EXPECT_EQ(clocks[3].mActorValue, AV::Willpower);
    EXPECT_EQ(clocks[4].mCode, feather);
    EXPECT_EQ(clocks[5].mCode, breath);
}

TEST(OblivionCombatMagicStore, HudKeepsOneClockPerEffectAndAttributeUntilTheLastSourceExpires)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    constexpr auto health = ESM::fourCC("FOHE");
    constexpr auto fortify = ESM::fourCC("FOAT");
    std::array<LiveSource, 5> sources;
    sources[0].mEffects = { { health, AV::Health, 5, {} } };
    sources[1].mEffects = { { health, AV::Health, 50, 12, 60 }, { health, AV::Health, 50, 16, 60 } };
    sources[2].mEffects = { { fortify, AV::Strength, 20, 10, 30 }, { fortify, AV::Endurance, 5, 2, 22 } };
    sources[3].mEffects = { { health, AV::Health, 60, 59, 60 }, { fortify, AV::Strength, 10, 5, 20 } };
    sources[4].mEffects = { { ESM::fourCC("NEYE"), AV::NightEyeBonus, 1, 0, 30 } };
    auto clocks = effectClocks(sources);
    ASSERT_EQ(clocks.size(), 3);
    EXPECT_EQ(clocks.front().mSource, 1);
    EXPECT_EQ(clocks.front().mCode, health);
    EXPECT_EQ(clocks.front().mTimer.mRemaining, 59);
    EXPECT_EQ(clocks.front().mTimer.mDuration, 60);
    EXPECT_EQ(clocks[1].mActorValue, AV::Strength);
    EXPECT_EQ(clocks[1].mTimer.mRemaining, 10);
    EXPECT_EQ(clocks[1].mTimer.mDuration, 30);
    EXPECT_EQ(clocks.back().mActorValue, AV::Endurance);
    sources[3].mEffects.clear();
    clocks = effectClocks(sources);
    ASSERT_EQ(clocks.size(), 3);
    EXPECT_EQ(clocks.front().mTimer.mRemaining, 16);
    sources[1].mEffects.clear();
    clocks = effectClocks(sources);
    ASSERT_EQ(clocks.size(), 2);
    EXPECT_EQ(clocks.front().mCode, fortify);
    EXPECT_TRUE(sources[0].permanent());
    // An older dose from a different timer list owns the rightmost slot.
    sources[3].mEffects.push_back({ health, AV::Health, 50, 25, 60 });
    clocks = effectClocks(sources);
    ASSERT_EQ(clocks.size(), 3);
    EXPECT_EQ(clocks[0].mCode, health);
    EXPECT_EQ(clocks[0].mSource, 3);
    EXPECT_EQ(clocks[1].mActorValue, AV::Strength);
    EXPECT_EQ(clocks[2].mActorValue, AV::Endurance);
}

TEST(OblivionCombatMagicStore, NightEyeColorRequiresAnIntactPixelShaderDeclaration)
{
    const auto word = [](auto value) { return bytes(Misc::toLittleEndian(value)); };
    const auto entry = [&](std::string name, const std::string& program) {
        name.resize(256);
        return name + word(static_cast<std::uint32_t>(program.size())) + program;
    };
    const auto read = [&](const std::string& program) {
        const auto entries = entry("NIGHTEYE000.vso", word(0u)) + entry("NIGHTEYE000.pso", program);
        std::istringstream stream(word(100u) + word(2u) + word(static_cast<std::uint32_t>(entries.size())) + entries);
        return Oblivion::Ui::readNightEyeColor(stream);
    };
    const auto def = [&](std::uint32_t reg, float red) {
        return word(81u) + word(reg) + word(red) + word(.25f) + word(.5f) + word(0.f);
    };
    const auto version = word(0xffff0103u);
    const auto declaration = def(0xa00f0003u, .75f);
    const auto prefix = version + word(0x0006fffeu) + def(0xa00f0003u, 1.f) + def(0xa00f0002u, .5f);
    EXPECT_EQ(read(prefix + declaration + word(0xffffu)), osg::Vec3f(.75f, .25f, .5f));
    EXPECT_FALSE(read(prefix));
    EXPECT_FALSE(read(prefix + declaration.substr(0, 20)));
    EXPECT_FALSE(read(prefix + def(0xa00f0003u, std::numeric_limits<float>::infinity())));
    EXPECT_FALSE(read(version + word(0x7ffffffeu) + declaration));
    EXPECT_FALSE(read(version + word(0x42u) + declaration));
}

TEST(OblivionCombatMagicStore, FirstSortedDoseDeterminesTheOrderOfMatchingDrainRows)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    std::vector<ActiveEffect> rows;
    const auto add = [&](unsigned av, unsigned magnitude, const char* label) {
        ESM4::SpellEffect effect{ ESM::fourCC("DRAT"), magnitude, 0, magnitude == 1 ? 60u : 120u, 0, av, {} };
        addActiveEffect(rows, effect, 0, label, {}, {}, magnitude == 1 ? "A" : "B");
    };
    add(AV::Intelligence, 10, "Intelligence");
    add(AV::Agility, 10, "Agility");
    add(AV::Willpower, 1, "Willpower");
    add(AV::Intelligence, 1, "Intelligence");
    sortActiveEffects(rows);
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0].mActorValue, AV::Willpower);
    EXPECT_EQ(rows[1].mActorValue, AV::Intelligence);
    EXPECT_EQ(rows[1].mTotal, 11u);
    ASSERT_EQ(rows[1].mSources.size(), 2u);
    EXPECT_EQ(rows[1].mSources.front().mText, "A (1)");
    EXPECT_EQ(rows[2].mActorValue, AV::Agility);
}

TEST(OblivionCombatMagicStore, ActiveRowsUseSchoolAndEffectNameBeforeAttributeOrSource)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    std::vector<ActiveEffect> rows;
    const auto add = [&](std::uint32_t code, unsigned av, unsigned school, const char* name, const char* label) {
        ESM4::EffectSetting setting;
        setting.mFullName = name;
        setting.mData.emplace().mSchool = school;
        ESM4::SpellEffect effect{ code, 1, 0, 10, 0, av, {} };
        addActiveEffect(rows, effect, 0, label, {}, {}, {}, &setting);
    };
    add(ESM::fourCC("FOHE"), AV::Health, 5, "Fortify Health", "Fortify Health");
    add(ESM::fourCC("DTCT"), AV::DetectLifeRange, 4, "Detect Life", "Detect Life");
    add(ESM::fourCC("FOAT"), AV::Endurance, 5, "Fortify Attribute", "Fortify Endurance");
    add(ESM::fourCC("FOAT"), AV::Strength, 5, "Fortify Attribute", "Fortify Strength");
    add(ESM::fourCC("NEYE"), AV::NightEyeBonus, 3, "Night-Eye", "Night-Eye");
    add(ESM::fourCC("DRAT"), AV::Willpower, 2, "Drain Attribute", "Drain Willpower");
    add(ESM::fourCC("DRAT"), AV::Intelligence, 2, "Drain Attribute", "Drain Intelligence");
    sortActiveEffects(rows);
    ASSERT_EQ(rows.size(), 7);
    EXPECT_EQ(rows[0].mActorValue, AV::Willpower);
    EXPECT_EQ(rows[1].mActorValue, AV::Intelligence);
    EXPECT_EQ(rows[2].mActorValue, AV::Endurance);
    EXPECT_EQ(rows[3].mActorValue, AV::Strength);
    EXPECT_EQ(rows[4].mActorValue, AV::Health);
    EXPECT_EQ(rows[5].mActorValue, AV::NightEyeBonus);
    EXPECT_EQ(rows[6].mActorValue, AV::DetectLifeRange);
}

TEST(OblivionCombatMagicStore, ActiveListProjectsResolvedPotencyAndSkipsSpentRestoration)
{
    using namespace Oblivion::Ui;
    namespace AV = ESM4::AV;
    ESM4::RuntimeActorValues player;
    const auto mead = ESM::FormKey::content("Oblivion.esm", 0xb1201);
    const auto food = ESM::FormKey::content("Oblivion.esm", 0x33686);
    const auto power = ESM::FormKey::content("Oblivion.esm", 0x22a6e);
    player.mPassiveAbilities.emplace().push_back({ power, { { 0, ESM::fourCC("FOAT"), AV::Strength, 8, 10 } } });
    for (int i = 0; i < 2; ++i)
        player.mPotionAttributeEffects.push_back({ mead, 60, 12.f + i, { { AV::Intelligence, -1 }, { AV::Willpower, -1 } } });
    player.mTimedMagic.push_back({ food, ESM4::MagicOrigin::Ingredient, 1, ESM::fourCC("FOHE"), AV::Health, 5, 1, .25f });
    std::vector<LiveEffect> lines;
    visitActorEffects(player, [&](const auto&, const LiveEffect& line, bool = false) { lines.push_back(line); });
    ASSERT_EQ(lines.size(), 6);
    EXPECT_EQ(lines[0].display().mMagnitude, 8);
    EXPECT_FALSE(lines[0].mRemaining);
    for (unsigned i = 1; i <= 4; ++i)
    {
        EXPECT_EQ(lines[i].mCode, ESM::fourCC("DRAT"));
        EXPECT_EQ(lines[i].display().mMagnitude, 1);
        EXPECT_EQ(lines[i].mActorValue, i % 2 ? AV::Intelligence : AV::Willpower);
        EXPECT_EQ(lines[i].mRemaining, i <= 2 ? 48 : 47);
    }
    EXPECT_EQ(lines.back().display().mMagnitude, 5);
    EXPECT_EQ(lines.back().mRemaining, .75f);
}

TEST(OblivionCombatMagicStore, HuntersSightUsesDetectLifeForItsIconAndNightEyeFirstInThePopup)
{
    Fixture fixture;
    const std::string eye = "Magic\\illusion_icons\\night_eye_illusion.dds";
    const std::string detect = "Magic\\mysticism_icons\\detect_life_mysticism.dds";
    const auto definition = [](std::uint32_t id, const std::string& code, const std::string& name,
                                const std::string& icon, std::uint32_t flags, float cost, unsigned value, unsigned school) {
        return record(ESM4::REC_MGEF, id,
            sub(ESM::fourCC("EDID"), code + '\0') + sub(ESM::fourCC("FULL"), name + '\0')
            + sub(ESM::fourCC("ICON"), icon + '\0')
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(cost) + bytes(value) + bytes(school)
                + bytes(-1) + std::string(44, '\0')));
    };
    fixture.load("oblivion.esm", {}, {
        definition(0x1885, "NEYE", "Night-Eye", eye, 0x01001912, 22.f, 41, 3),
        definition(0x1871, "DTCT", "Detect Life", detect, 0x81001812, .08f, 58, 4),
        floatSetting(0xcd320, "fMagicCostScale", 1.28f) });
    ESM4::Spell spell;
    spell.mData = ESM4::SpellData{ESM4::SpellData::LesserPower, 5, 4};
    spell.mEffects = { { ESM::fourCC("NEYE"), 0, 0, 30, ESM4::SpellEffect::Self, 41, {} },
        { ESM::fourCC("DTCT"), 100, 0, 30, ESM4::SpellEffect::Self, 58, {} } };
    const auto shown = MWWorld::describeOblivionSpell(fixture.mStore, spell, {5, 5, 5, 5, 100, 5}, 50);
    EXPECT_EQ(shown.mIcon, detect);
    EXPECT_LT(shown.mDescription.find("Night-Eye"), shown.mDescription.find("Detect Life"));
    EXPECT_NE(shown.mDescription.find("Detect Life"), std::string::npos);
    EXPECT_EQ(Oblivion::Ui::spellIcon(fixture.mStore, {}), "");
    fixture.load("patch.esp", {"oblivion.esm"}, {floatSetting(0xcd320, "fMagicCostScale", 1.f)});
    EXPECT_EQ(Oblivion::Ui::spellIcon(fixture.mStore, spell.mEffects), eye);
}

TEST(OblivionCombatMagicStore, DisplaysTutorialHealingWithWinningNativeCostSettings)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {healingEffect(), healingSpell(),
        effectSetting(0x98700, "sMagicEffectItemPointsPlural", "pts"),
        effectSetting(0x98701, "sMagicEffectItemOn", "on"),
        effectSetting(0x98702, "sMagicRangeSelf", "Self"),
        floatSetting(0xcd320, "fMagicCostScale", 1.28f),
        floatSetting(0x6c64c, "fMagicCasterSkillCostBase", .2f)});
    auto value = describeHealing(fixture);
    ASSERT_TRUE(value.mCost);
    EXPECT_FLOAT_EQ(*value.mCost, 19.f); // Independent original-executable tutorial cost case.
    EXPECT_EQ(value.mDescription, "Restore Health 8 pts on Self");
    EXPECT_EQ(value.mIcon, "magic\\restorehealth.dds");
    fixture.load("patch.esp", {"oblivion.esm"}, {healingSpell(1),
        effectSetting(0x98700, "sMagicEffectItemPointsPlural", "units"),
        effectSetting(0x98701, "sMagicEffectItemOn", "for"),
        effectSetting(0x98702, "sMagicRangeSelf", "caster")});
    value = describeHealing(fixture);
    EXPECT_EQ(value.mDescription, "Restore Health 8 units for caster");
    ASSERT_TRUE(value.mCost);
    EXPECT_NEAR(*value.mCost, 32.16f, .001f); // Manual flag uses authored24, before display rounding.
}

TEST(OblivionCombatMagicStore, MissingAndDeletedEffectsDoNotInventSpellCost)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {healingSpell()});
    EXPECT_FALSE(describeHealing(fixture).mCost);
    Fixture complete;
    complete.load("oblivion.esm", {}, {healingSpell(), healingEffect()});
    EXPECT_TRUE(describeHealing(complete).mCost);
    complete.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_MGEF, 0x188c, {}, true)});
    EXPECT_FALSE(describeHealing(complete).mCost);
}

namespace
{
    std::string shockEffect(float speed = 2.f, std::uint32_t id = 0x189b)
    {
        const auto data = bytes(0x25001c75u) + bytes(7.8f) + bytes(8u) + bytes(2u) + bytes(68)
            + std::string(8, '\0') + bytes(speed) + std::string(32, '\0');
        return record(ESM4::REC_MGEF, id,
            sub(ESM::fourCC("EDID"), std::string("SHDG\0", 5))
            + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\shockbolt.NIF") + '\0')
            + sub(ESM::fourCC("DATA"), data));
    }

    std::string staffEnchantment(std::uint32_t magnitude = 5, std::uint32_t duration = 0, std::uint32_t area = 0)
    {
        const auto enit = bytes(1u) + bytes(13u) + bytes(13u) + std::string(4, '\0');
        const auto efit = bytes(ESM::fourCC("SHDG")) + bytes(magnitude) + bytes(area)
            + bytes(duration) + bytes(2u) + bytes(8u);
        return record(ESM4::REC_ENCH, 0x66c42, sub(ESM::fourCC("ENIT"), enit)
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("SHDG"))) + sub(ESM::fourCC("EFIT"), efit));
    }

    std::string staff()
    {
        const auto data = bytes(4u) + bytes(1.f) + bytes(1.f) + bytes(0u) + bytes(50u)
            + bytes(20u) + bytes(8.f) + bytes(std::uint16_t{0});
        return record(ESM4::REC_WEAP, 0x66c45, sub(ESM::fourCC("DATA"), data)
            + sub(ESM::fourCC("ENAM"), bytes(0x66c42u))
            + sub(ESM::fourCC("ANAM"), bytes(std::uint16_t{150})));
    }

    auto resolveStaff(const Fixture& fixture)
    {
        const auto* weapon = fixture.mStore.get<ESM4::Weapon>().search(ESM::FormId{0x66c45, 1});
        if (!weapon) throw std::runtime_error("missing fixture staff");
        return MWWorld::resolveOblivionStaffCastInputs(fixture.mStore, *weapon);
    }
}

TEST(OblivionCombatMagicStore, StaffTargetDamageUsesWinningEnchantmentAndAsset)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {shockEffect(), staffEnchantment(), staff()});
    const auto before = fixture.mStore.getFormKeyIndex().serialize();
    auto input = resolveStaff(fixture);
    ASSERT_TRUE(input);
    EXPECT_EQ(input->mEnchantment, ESM::FormKey::content("Oblivion.esm", 0x66c42));
    EXPECT_FLOAT_EQ(input->mAuthoredChargeCost, 13);
    EXPECT_FLOAT_EQ(input->mMaximumCharge, 150);
    EXPECT_FLOAT_EQ(input->mDamage.mMagnitude, 5);
    EXPECT_EQ(input->mDamage.mResistanceActorValue, 68);
    EXPECT_FLOAT_EQ(input->mDamage.mProjectileSpeedFactor, 2);
    EXPECT_EQ(input->mDamage.mModel, "MagicEffects\\shockbolt.NIF");
    EXPECT_EQ(fixture.mStore.getFormKeyIndex().serialize(), before);
    fixture.load("patch.esp", {"oblivion.esm"}, {staffEnchantment(7, 0, 10), shockEffect(1.5f)});
    input = resolveStaff(fixture);
    ASSERT_TRUE(input);
    EXPECT_FLOAT_EQ(input->mDamage.mMagnitude, 7);
    EXPECT_FLOAT_EQ(input->mDamage.mProjectileSpeedFactor, 1.5f);
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"},
        {record(ESM4::REC_ENCH, 0x66c42, {}, true)});
    EXPECT_FALSE(resolveStaff(fixture));
}

TEST(OblivionCombatMagicStore, ThunderboltStaffRequiresBothTimedAreaEffects)
{
    const auto weakness = record(ESM4::REC_MGEF, 0x18ac,
        sub(ESM::fourCC("EDID"), std::string("WKSH\0", 5))
        + sub(ESM::fourCC("DATA"), bytes(16784511u) + bytes(0.1f) + bytes(68u) + bytes(2u)
            + bytes(64) + std::string(44, '\0')));
    const auto effect = [](std::uint32_t code, unsigned magnitude, unsigned area, unsigned duration, unsigned av) {
        return sub(ESM::fourCC("EFID"), bytes(code)) + sub(ESM::fourCC("EFIT"),
            bytes(code) + bytes(magnitude) + bytes(area) + bytes(duration) + bytes(2u) + bytes(av));
    };
    const auto enchantment = [&](unsigned area, unsigned duration, unsigned av) {
        return record(ESM4::REC_ENCH, 0x66c42,
            sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(144u) + bytes(144u) + bytes(1u))
            + effect(ESM::fourCC("SHDG"), 30, 10, 2, 8)
            + effect(ESM::fourCC("WKSH"), 100, area, duration, av));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {shockEffect(), staff(), enchantment(10, 2, 68)});
    EXPECT_FALSE(resolveStaff(fixture));
    fixture.load("patch.esp", {"oblivion.esm"}, {weakness});
    const auto inputs = resolveStaff(fixture);
    ASSERT_TRUE(inputs);
    EXPECT_EQ(inputs->mDamage.mEffectCode, ESM::fourCC("SHDG"));
    EXPECT_FLOAT_EQ(inputs->mDamage.mMagnitude, 30.f);
    EXPECT_FLOAT_EQ(inputs->mAuthoredChargeCost, 144.f);
    for (const auto& invalid : {enchantment(5, 2, 68), enchantment(10, 0, 68), enchantment(10, 2, 61)})
    {
        Fixture bad;
        bad.load("oblivion.esm", {}, {shockEffect(), staff(), weakness, invalid});
        EXPECT_FALSE(resolveStaff(bad));
    }
}

TEST(OblivionCombatMagicStore, StaffRecastRefreshesWeaknessWithoutStackingTheSameCaster)
{
    using MWMechanics::CombatDetail::applyTimedEnchantmentModifier;
    ESM4::RuntimeActorValues recipient;
    recipient.mActor = ESM::FormKey::dynamic("player", 1);
    recipient.mOwner = ESM4::ActorValueOwner::Player;
    const auto staffKey = ESM::FormKey::content("oblivion.esm", 0x090c46);
    const auto caster = ESM::FormKey::content("oblivion.esm", 0x018138);
    applyTimedEnchantmentModifier(recipient, {staffKey, caster, 8, -30, 1});
    applyTimedEnchantmentModifier(recipient, {staffKey, caster, 68, -100, 1});
    applyTimedEnchantmentModifier(recipient, {staffKey, caster, 8, -60, 2});
    applyTimedEnchantmentModifier(recipient, {staffKey, caster, 68, -100, 2});
    ASSERT_EQ(recipient.mMeleeEnchantmentModifiers.size(), 2u);
    EXPECT_FLOAT_EQ(recipient.mMeleeEnchantmentModifiers.front().mDelta, -60.f);
    EXPECT_FLOAT_EQ(recipient.mMeleeEnchantmentModifiers.back().mRemaining, 2.f);
    EXPECT_EQ(recipient.mValues[68].mModifiers[0], -100.f);
    EXPECT_FALSE(recipient.mValues[8].mModifiers[0]);
}

TEST(OblivionCombatMagicStore, StaffRecognizesAreaDamageFatigue)
{
    const auto code = ESM::fourCC("DGFA");
    const auto effect = record(ESM4::REC_MGEF, 0x1880,
        sub(ESM::fourCC("EDID"), bytes(code) + '\0')
        + sub(ESM::fourCC("DATA"), bytes(0x01001c75u) + bytes(4.4f) + bytes(10u) + bytes(2u)
            + bytes(64) + std::string(8, '\0') + bytes(1.f) + std::string(32, '\0'))
        + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\destruction.NIF") + '\0'));
    const auto enchantment = [&](unsigned actorValue) {
        return record(ESM4::REC_ENCH, 0x66c42,
            sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(111u) + bytes(111u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(50u) + bytes(15u) + bytes(0u) + bytes(2u) + bytes(actorValue)));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect, enchantment(10), staff()});
    const auto inputs = resolveStaff(fixture);
    ASSERT_TRUE(inputs);
    EXPECT_EQ(inputs->mDamage.mEffectCode, code);
    EXPECT_EQ(inputs->mDamage.mResistanceActorValue, 64);
    EXPECT_FLOAT_EQ(inputs->mDamage.mMagnitude, 50);
    EXPECT_FLOAT_EQ(inputs->mAuthoredChargeCost, 111);
    fixture.load("patch.esp", {"oblivion.esm"}, {enchantment(8)});
    EXPECT_FALSE(resolveStaff(fixture));
}

TEST(OblivionCombatMagicStore, CreatureSnowballRequiresOwnedInstantFrostAndFatigueEffects)
{
    const auto frost = ESM::fourCC("FRDG");
    const auto fatigue = ESM::fourCC("DGFA");
    const auto effect = [](unsigned id, unsigned code, unsigned attribute, int resistance, std::string model) {
        return record(ESM4::REC_MGEF, id, sub(ESM::fourCC("EDID"), bytes(code) + '\0')
            + sub(ESM::fourCC("DATA"), bytes(0x01001c75u) + bytes(4.4f) + bytes(attribute) + bytes(2u)
                + bytes(resistance) + std::string(8, '\0') + bytes(1.f) + std::string(32, '\0'))
            + sub(ESM::fourCC("MODL"), model + '\0'));
    };
    const auto entry = [](unsigned code, unsigned magnitude, unsigned duration, unsigned attribute) {
        return sub(ESM::fourCC("EFID"), bytes(code)) + sub(ESM::fourCC("EFIT"),
            bytes(code) + bytes(magnitude) + bytes(0u) + bytes(duration) + bytes(2u) + bytes(attribute));
    };
    const auto spell = [&](unsigned duration) {
        return record(ESM4::REC_SPEL, 0xcd3f9,
            sub(ESM::fourCC("SPIT"), bytes(3u) + bytes(20u) + bytes(1u) + bytes(1u))
            + entry(frost, 10, 0, 8) + entry(fatigue, 9, duration, 10));
    };
    const auto owned = ESM::FormKey::content("Oblivion.esm", 0x33e70);
    const auto unowned = ESM::FormKey::content("Oblivion.esm", 0x33e71);
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect(0x187b, frost, 8, 62, "MagicEffects\\frostCloud.NIF"),
        effect(0x1864, fatigue, 10, 64, "MagicEffects\\destruction.NIF"), spell(0),
        record(ESM4::REC_CREA, 0x33e70, sub(ESM::fourCC("SPLO"), bytes(0xcd3f9u))),
        record(ESM4::REC_CREA, 0x33e71, {})});
    const auto inputs = MWWorld::resolveOblivionCreatureCombatSpell(fixture.mStore, owned);
    ASSERT_TRUE(inputs);
    EXPECT_EQ(inputs->mSpell, ESM::FormKey::content("Oblivion.esm", 0xcd3f9));
    EXPECT_FLOAT_EQ(inputs->mCost, 20);
    EXPECT_FLOAT_EQ(inputs->mDamage.mMagnitude, 10);
    EXPECT_FLOAT_EQ(inputs->mFatigueDamage, 9);
    EXPECT_FALSE(MWWorld::resolveOblivionCreatureCombatSpell(fixture.mStore, unowned, inputs->mSpell));
    fixture.load("patch.esp", {"oblivion.esm"}, {spell(1)});
    EXPECT_FALSE(MWWorld::resolveOblivionCreatureCombatSpell(fixture.mStore, owned, inputs->mSpell));
}

TEST(OblivionCombatMagicStore, StaffTargetDamageRejectsTimedAmbiguousAndInvalidProjectiles)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {shockEffect(), staffEnchantment(5, 2), staff()});
    EXPECT_FALSE(resolveStaff(fixture)); // No partial immediate substitution for a timed effect.
    fixture.load("patch.esp", {"oblivion.esm"}, {staffEnchantment()});
    ASSERT_TRUE(resolveStaff(fixture));
    fixture.load("other.esm", {}, {shockEffect(2, 0x800)});
    EXPECT_FALSE(resolveStaff(fixture));

    for (float speed : {0.f, -1.f, std::numeric_limits<float>::infinity()})
    {
        Fixture invalid;
        invalid.load("oblivion.esm", {}, {shockEffect(speed), staffEnchantment(), staff()});
        EXPECT_FALSE(resolveStaff(invalid));
    }
    Fixture deleted;
    deleted.load("oblivion.esm", {}, {shockEffect(), staffEnchantment(), staff()});
    deleted.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_MGEF, 0x189b, {}, true)});
    EXPECT_FALSE(resolveStaff(deleted));
}

namespace
{
    std::string fireDefinition()
    {
        return record(ESM4::REC_MGEF, 0x1872,
            sub(ESM::fourCC("EDID"), std::string("FIDG\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(0x21001c75u) + bytes(7.5f)
                + bytes(8u) + bytes(2u) + bytes(std::int32_t(61)) + std::string(44, '\0')));
    }

    std::string fireSpell(unsigned magnitude = 6, unsigned duration = 2, unsigned range = 1, unsigned area = 0)
    {
        return record(ESM4::REC_SPEL, 0x689b0,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(14u) + bytes(0u) + bytes(0x40u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("FIDG")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("FIDG")) + bytes(magnitude)
                + bytes(area) + bytes(duration) + bytes(range) + bytes(8u)));
    }
}

TEST(OblivionCombatMagicStore, EnvironmentalFireUsesWinningTimedTouchProfileWithoutPartialEffects)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {fireDefinition(), fireSpell()});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x689b0);
    const auto resolve = [&] {
        const auto* spell = fixture.mStore.get<ESM4::Spell>().search(key);
        return spell ? MWWorld::resolveOblivionEnvironmentalFire(fixture.mStore, *spell)
            : std::optional<MWWorld::OblivionEnvironmentalFire>{};
    };
    ASSERT_TRUE(resolve());
    EXPECT_EQ(resolve()->mSpell, key);
    EXPECT_FLOAT_EQ(resolve()->mMagnitude, 6);
    EXPECT_FLOAT_EQ(resolve()->mDuration, 2);
    fixture.load("patch.esp", {"oblivion.esm"}, {fireSpell(9, 3)});
    ASSERT_TRUE(resolve());
    EXPECT_FLOAT_EQ(resolve()->mMagnitude, 9);
    EXPECT_FLOAT_EQ(resolve()->mDuration, 3);
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"},
        {record(ESM4::REC_SPEL, 0x689b0, {}, true)});
    EXPECT_FALSE(resolve());

    for (const auto& input : {fireSpell(0), fireSpell(6, 0), fireSpell(6, 2, 0),
             fireSpell(6, 2, 2), fireSpell(6, 2, 1, 10)})
    {
        Fixture invalid;
        invalid.load("oblivion.esm", {}, {fireDefinition(), input});
        EXPECT_FALSE(MWWorld::resolveOblivionEnvironmentalFire(invalid.mStore,
            *invalid.mStore.get<ESM4::Spell>().search(key)));
    }
    Fixture ambiguous;
    ambiguous.load("oblivion.esm", {}, {fireDefinition(), fireSpell()});
    ambiguous.load("other.esm", {}, {fireDefinition()});
    EXPECT_FALSE(MWWorld::resolveOblivionEnvironmentalFire(ambiguous.mStore,
        *ambiguous.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionCombatMagicStore, EnvironmentalFireOwnershipRoundTripsAndRejectsMalformedTimersAtomically)
{
    ESM4::RuntimeReferenceState reference;
    reference.mCustomState["unrelated"] = std::int64_t(7);
    const MWWorld::OblivionEnvironmentalFire effect{
        ESM::FormKey::content("oblivion.esm", 0x689b0), 6, 2, .5f};
    EXPECT_FALSE(MWWorld::readOblivionEnvironmentalFire(reference));
    MWWorld::writeOblivionEnvironmentalFire(reference, effect);
    EXPECT_EQ(MWWorld::readOblivionEnvironmentalFire(reference), effect);
    const auto before = reference;
    for (const auto& key : {"native.fire.spell", "native.fire.duration", "native.fire.elapsed"})
    {
        auto partial = before;
        partial.mCustomState.erase(key);
        EXPECT_THROW(MWWorld::readOblivionEnvironmentalFire(partial), std::invalid_argument);
    }
    auto unknown = before;
    unknown.mCustomState["native.fire.unknown"] = 0.;
    EXPECT_THROW(MWWorld::readOblivionEnvironmentalFire(unknown), std::invalid_argument);
    for (float elapsed : {-1.f, 2.f, std::numeric_limits<float>::quiet_NaN()})
    {
        auto bad = effect; bad.mElapsed = elapsed;
        EXPECT_THROW(MWWorld::writeOblivionEnvironmentalFire(reference, bad), std::invalid_argument);
        EXPECT_EQ(reference, before);
        auto malformed = before; malformed.mCustomState["native.fire.elapsed"] = double(elapsed);
        EXPECT_THROW(MWWorld::readOblivionEnvironmentalFire(malformed), std::invalid_argument);
    }
    MWWorld::writeOblivionEnvironmentalFire(reference, std::nullopt);
    EXPECT_FALSE(MWWorld::readOblivionEnvironmentalFire(reference));
    EXPECT_EQ(reference.mCustomState.size(), 1u);
    EXPECT_EQ(std::get<std::int64_t>(reference.mCustomState.at("unrelated")), 7);
}

TEST(OblivionCombatMagicStore, AreaFireRetainsEachRecipientsStrengthAndRemainingTime)
{
    ESM4::RuntimeReferenceState reference;
    const auto player = ESM::FormKey::dynamic("player", 1);
    const auto other = ESM::FormKey::content("oblivion.esm", 0xbe4a);
    MWWorld::OblivionEnvironmentalFire fire{ESM::FormKey::content("oblivion.esm", 0x55b6), 2, 5, 0,
        {{player, {1.f, 1.5f}}, {other, {.75f, 0.f}}}};
    MWWorld::writeOblivionEnvironmentalFire(reference, fire);
    EXPECT_EQ(MWWorld::readOblivionEnvironmentalFire(reference), fire);

    auto incomplete = reference;
    incomplete.mCustomState.erase("native.fire.age." + player.serialize());
    EXPECT_THROW(MWWorld::readOblivionEnvironmentalFire(incomplete), std::invalid_argument);
    incomplete = reference;
    incomplete.mCustomState.erase("native.fire.target." + other.serialize());
    EXPECT_THROW(MWWorld::readOblivionEnvironmentalFire(incomplete), std::invalid_argument);

    fire.mTargets.erase(player);
    fire.mTargets.at(other).mElapsed = 4.f;
    MWWorld::writeOblivionEnvironmentalFire(reference, fire);
    EXPECT_EQ(MWWorld::readOblivionEnvironmentalFire(reference), fire);
    fire.mTargets.at(other).mElapsed = 5.f;
    EXPECT_THROW(MWWorld::writeOblivionEnvironmentalFire(reference, fire), std::invalid_argument);
}

TEST(OblivionCombatMagicStore, EatingFoodAppliesOnlyTheFirstEffectAtTheSavedFoodDose)
{
    Fixture fixture;
    constexpr auto fortify = ESM::fourCC("FOHE");
    const auto data = bytes(0x01001c72u) + bytes(.14f) + bytes(8u) + bytes(5u) + bytes(-1)
        + std::string(44, '\0');
    const auto effect = [](unsigned code, unsigned av) {
        return sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(15u) + bytes(0u) + bytes(1u) + bytes(0u) + bytes(av));
    };
    fixture.load("oblivion.esm", {}, {
        record(ESM4::REC_MGEF, 0x1877, sub(ESM::fourCC("EDID"), std::string("FOHE\0", 5))
            + sub(ESM::fourCC("DATA"), data)),
        record(ESM4::REC_INGR, 0x33686, sub(ESM::fourCC("ENIT"), bytes(2u) + bytes(0x403u))
            + effect(fortify, 8) + effect(ESM::fourCC("DGFA"), 10)) });
    const auto key = ESM::FormKey::content("oblivion.esm", 0x33686);
    const auto* ingredient = fixture.mStore.search<ESM4::Ingredient>(key);
    ASSERT_TRUE(ingredient);
    const auto dose = MWWorld::foodEffect(fixture.mStore, *ingredient);
    ASSERT_TRUE(dose);
    EXPECT_EQ(dose->mMagnitude, 5);
    EXPECT_EQ(dose->mDuration, 1);
    EXPECT_EQ(ingredient->mEffects.front().mMagnitude, 15);

    ESM4::RuntimeActorValues actor;
    actor.mActor = ESM::FormKey::dynamic("player", 1);
    actor.mOwner = ESM4::ActorValueOwner::Player;
    ASSERT_TRUE(ESM4::applyTimedMagic(actor, key, ESM4::MagicOrigin::Ingredient, { &*dose, 1 }));
    ASSERT_EQ(actor.mTimedMagic.size(), 1);
    EXPECT_EQ(actor.mTimedMagic.front().mCode, fortify);
    EXPECT_EQ(ESM4::activePotionCount(actor), 0);
    ESM4::advanceTimedMagic(actor, .5f, false);
    ASSERT_EQ(actor.mTimedMagic.size(), 1);
    auto saved = actor.mTimedMagic.front();
    EXPECT_NO_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr));
    saved.mMagnitude = 15;
    EXPECT_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr), std::invalid_argument);
    saved.mMagnitude = 5;
    saved.mCode = ESM::fourCC("DGFA");
    EXPECT_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr), std::invalid_argument);
    ESM4::advanceTimedMagic(actor, .5f, false);
    EXPECT_TRUE(actor.mTimedMagic.empty());

    auto changed = *ingredient;
    changed.mEffects.front().mRange = ESM4::SpellEffect::Touch;
    EXPECT_FALSE(MWWorld::foodEffect(fixture.mStore, changed));
    changed = *ingredient;
    changed.mEnchantment.flags = 1;
    EXPECT_FALSE(MWWorld::foodEffect(fixture.mStore, changed));
    changed = *ingredient;
    changed.mScriptId = ESM::FormId{ 0x900, 1 };
    EXPECT_FALSE(MWWorld::foodEffect(fixture.mStore, changed));
}

TEST(OblivionCombatMagicStore, RawIngredientsResolveWinningFirstEffectAndValidateTheDoseAfterSkillChanges)
{
    using namespace ESM4;
    const auto def = [](unsigned id, unsigned code, unsigned flags, float cost, unsigned field) {
        return record(REC_MGEF, id, sub(ESM::fourCC("EDID"), bytes(code) + '\0')
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(cost) + bytes(field) + bytes(5u)
                + bytes(-1) + std::string(44, '\0')));
    };
    const auto entry = [](unsigned code, unsigned field, unsigned amount = 15, unsigned duration = 0) {
        return sub(ESM::fourCC("EFID"), bytes(code)) + sub(ESM::fourCC("EFIT"),
            bytes(code) + bytes(amount) + bytes(0u) + bytes(duration) + bytes(0u) + bytes(field));
    };
    const auto item = [](unsigned id, std::string effects, unsigned flags = 1) {
        return record(REC_INGR, id, sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(flags)) + effects);
    };
    constexpr auto resist = ESM::fourCC("RSDI");
    constexpr auto light = ESM::fourCC("LGHT");
    constexpr auto eye = ESM::fourCC("NEYE");
    constexpr auto restore = ESM::fourCC("REAT");
    constexpr auto fortify = ESM::fourCC("FOAT");
    constexpr auto fatigue = ESM::fourCC("REFA");
    constexpr auto cure = ESM::fourCC("CUPO");
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {
        def(0x188f, resist, 0x100187a, .5f, AV::ResistDisease),
        def(0x1882, light, 0x80001872, .051f, 0),
        def(0x1885, eye, 0x1001912, 22.f, AV::NightEyeBonus),
        def(0x1889, restore, 0x100870, 38.f, 0),
        def(0x1875, fortify, 0x101c72, .6f, 0),
        def(0x188b, fatigue, 0x1000870, 2.f, AV::Fatigue),
        def(0x1862, cure, 0x9f0, 600.f, 0),
        item(0xa7933, entry(resist, AV::ResistDisease) + entry(light, AV::Health), 0x401),
        item(0xa792c, entry(light, AV::Health)),
        item(0x33672, entry(eye, AV::NightEyeBonus, 0, 15)),
        item(0x7d04e, entry(restore, AV::Intelligence)),
        item(0x2ee72, entry(fortify, AV::Personality, 15, 1)),
        item(0x23d89, entry(fatigue, AV::Fatigue), 3),
        item(0x44e62, entry(cure, AV::Health, 0)) });
    const auto key = [](unsigned id) { return ESM::FormKey::content("oblivion.esm", id); };
    const auto check = [&](unsigned id, float skill, unsigned amount, unsigned field) {
        SCOPED_TRACE(id);
        const auto* source = fixture.mStore.search<Ingredient>(key(id));
        ASSERT_NE(source, nullptr);
        const auto dose = MWWorld::rawIngredientEffect(fixture.mStore, *source, skill, 50);
        ASSERT_TRUE(dose);
        EXPECT_FALSE(MWWorld::foodEffect(fixture.mStore, *source));
        RuntimeActorValues actor;
        actor.mActor = ESM::FormKey::dynamic("player", 1);
        actor.mOwner = ActorValueOwner::Player;
        ASSERT_TRUE(applyTimedMagic(actor, key(id), MagicOrigin::Ingredient, { &*dose, 1 }));
        ASSERT_EQ(actor.mTimedMagic.size(), 1u);
        auto saved = actor.mTimedMagic.front();
        EXPECT_EQ(saved.mCode, source->mEffects.front().mId);
        EXPECT_EQ(saved.mMagnitude, amount);
        EXPECT_EQ(saved.mActorValue, field);
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr));
        ++saved.mActorValue;
        EXPECT_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr), std::invalid_argument);
        --saved.mActorValue;
        saved.mDuration += 300;
        EXPECT_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr), std::invalid_argument);
        saved.mDuration -= 300;
        saved.mMagnitude += 1;
        EXPECT_THROW(MWWorld::validatePlayerMagic(fixture.mStore, saved, nullptr), std::invalid_argument);
    };
    check(0xa7933, 5, 2, AV::ResistDisease);
    check(0xa7933, 100, 8, AV::ResistDisease);
    check(0xa792c, 100, 21, 0);
    check(0x33672, 100, 1, AV::NightEyeBonus);
    check(0x7d04e, 5, 0, AV::Intelligence);
    check(0x2ee72, 25, 4, AV::Personality);
    const auto* bread = fixture.mStore.search<Ingredient>(key(0x23d89));
    ASSERT_TRUE(bread);
    EXPECT_FALSE(MWWorld::rawIngredientEffect(fixture.mStore, *bread, 100, 50));
    const auto food = MWWorld::foodEffect(fixture.mStore, *bread);
    ASSERT_TRUE(food);
    EXPECT_EQ(food->mMagnitude, 5);
    EXPECT_EQ(food->mDuration, 1);
    const auto* tooth = fixture.mStore.search<Ingredient>(key(0x44e62));
    ASSERT_TRUE(tooth);
    const auto instant = MWWorld::rawIngredientEffect(fixture.mStore, *tooth, 5, 50);
    ASSERT_TRUE(instant);
    EXPECT_EQ(instant->mId, cure);
    EXPECT_EQ(instant->mDuration, 0);

    const auto* seeds = fixture.mStore.search<Ingredient>(key(0xa7933));
    ASSERT_TRUE(seeds);
    auto wrong = *seeds;
    const auto rejects = [&] { return !MWWorld::rawIngredientEffect(fixture.mStore, wrong, 100, 50); };
    wrong.mFlags |= Rec_Persistent;
    EXPECT_TRUE(rejects());
    wrong = *seeds;
    wrong.mScriptId = ESM::FormId{ 0x900, 1 };
    EXPECT_TRUE(rejects());
    wrong = *seeds;
    wrong.mEffects.front().mActorValue = AV::Strength;
    EXPECT_TRUE(rejects());
    wrong = *seeds;
    wrong.mEffects.front().mRange = SpellEffect::Touch;
    EXPECT_TRUE(rejects());
    wrong = *seeds;
    fixture.load("patch.esp", { "oblivion.esm" }, { record(REC_MGEF, 0x188f, {}, true) });
    EXPECT_TRUE(rejects());
}

TEST(OblivionMagicContent, IngredientUseAdmitsOnlyFirstRestoreFatigueAndRechecksWinningContent)
{
    Fixture fixture;
    const auto definition = [&](std::uint32_t flags) {
        const auto data = bytes(flags) + bytes(2.f) + bytes(10u) + bytes(5u) + bytes(-1)
            + std::string(44, '\0');
        return record(ESM4::REC_MGEF, 0x188b, sub(ESM::fourCC("EDID"), std::string("REFA\0", 5))
            + sub(ESM::fourCC("DATA"), data));
    };
    const auto efit = bytes(ESM::fourCC("REFA")) + bytes(15u) + bytes(0u) + bytes(1u) + bytes(0u) + bytes(10u);
    fixture.load("oblivion.esm", {}, {definition(0x01000870), record(ESM4::REC_INGR, 0x33681,
        sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(3u))
        + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REFA"))) + sub(ESM::fourCC("EFIT"), efit))});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x33681);
    const auto* original = fixture.mStore.search<ESM4::Ingredient>(key);
    ASSERT_NE(original, nullptr);
    EXPECT_TRUE(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, *original));
    for (int alteration = 0; alteration < 7; ++alteration)
    {
        auto changed = *original;
        if (alteration == 0) changed.mEffects.front().mId = ESM::fourCC("DGAT");
        if (alteration == 1) changed.mEffects.front().mRange = 1;
        if (alteration == 2) changed.mEffects.front().mActorValue = 8;
        if (alteration == 3) changed.mEffects.clear();
        if (alteration == 4) changed.mScriptId = ESM::FormId{0x900, 1};
        if (alteration == 5) changed.mEffects.front().mMagnitude = 0;
        if (alteration == 6) changed.mEffects.front().mDuration = 0;
        EXPECT_FALSE(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, changed));
    }
    ESM4::RuntimeState saved;
    ESM4::RuntimeActorValues actor;
    actor.mIngredientRestoration.push_back({key, .25f}); saved.mNativeActorValues.push_back(actor);
    EXPECT_NO_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, saved));
    fixture.load("patch.esp", {"oblivion.esm"}, {definition(0x01000871)});
    EXPECT_FALSE(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, *original));
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, saved), std::invalid_argument);
}

TEST(OblivionMagicContent, NoviceBonemealResolvesSignedProfileAndRechecksSavedPotency)
{
    Fixture fixture;
    const auto definition = [&](unsigned flags) {
        return record(ESM4::REC_MGEF, 0x1864,
            sub(ESM::fourCC("EDID"), std::string("DGFA\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(4.4f) + bytes(10u)
                + bytes(2u) + bytes(64) + std::string(44, '\0')));
    };
    fixture.load("oblivion.esm", {}, {definition(0x01001c75), record(ESM4::REC_INGR, 0x1ebff,
        sub(ESM::fourCC("ENIT"), bytes(5u) + bytes(0x00045401u))
        + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("DGFA")))
        + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("DGFA")) + bytes(15u) + bytes(0u)
            + bytes(1u) + bytes(0u) + bytes(10u)))});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x1ebff);
    const auto* ingredient = fixture.mStore.search<ESM4::Ingredient>(key);
    ASSERT_NE(ingredient, nullptr);
    EXPECT_EQ(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, *ingredient),
        ESM4::NoviceIngredientFatigueDamage);
    auto food = *ingredient;
    food.mEnchantment.flags = 3;
    EXPECT_FALSE(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, food));
    ESM4::RuntimeState state;
    ESM4::RuntimeActorValues actor;
    actor.mIngredientRestoration = {{key, 2.f, -1.f, 3.f}};
    state.mNativeActorValues = {actor};
    EXPECT_NO_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state));
    state.mNativeActorValues[0].mIngredientRestoration[0].mMagnitude = 5.f;
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
    state.mNativeActorValues = {actor};
    fixture.load("patch.esp", {"oblivion.esm"}, {definition(0x01001c74)});
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
}

namespace
{
    std::string flashBoltEnchantment(unsigned type = 0, unsigned duration = 0, unsigned magnitude = 20,
        unsigned range = 2)
    {
        return record(ESM4::REC_ENCH, 0x5c057,
            sub(ESM::fourCC("ENIT"), bytes(type) + bytes(52u) + bytes(52u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("FIDG")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("FIDG")) + bytes(magnitude)
                + bytes(0u) + bytes(duration) + bytes(range) + bytes(8u)));
    }

    std::string flashBoltBook(unsigned flags = 1)
    {
        return record(ESM4::REC_BOOK, 0x888bf,
            sub(ESM::fourCC("DATA"), bytes(static_cast<std::uint8_t>(flags))
                + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
            + sub(ESM::fourCC("ENAM"), bytes(0x5c057u)));
    }

    std::string flashBoltEffect()
    {
        const auto data = bytes(0x21001c75u) + bytes(7.5f) + bytes(8u) + bytes(2u) + bytes(61)
            + std::string(8, '\0') + bytes(1.f) + std::string(32, '\0');
        return record(ESM4::REC_MGEF, 0x1872,
            sub(ESM::fourCC("EDID"), std::string("FIDG\0", 5))
            + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\fireball.NIF") + '\0')
            + sub(ESM::fourCC("DATA"), data));
    }

    auto resolveFlashBolt(const Fixture& fixture)
    {
        const auto* book = fixture.mStore.get<ESM4::Book>().search(ESM::FormId{0x888bf, 1});
        if (!book) throw std::runtime_error("missing fixture scroll");
        return MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *book);
    }
}

TEST(OblivionCombatMagicStore, WornFireRequiresASingleConstantSelfEffectOnApparel)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, { flashBoltEnchantment(3, 0, 150, 0), flashBoltEffect() });
    const auto key = ESM::FormKey::content("oblivion.esm", 0x5c057);
    const auto* original = fixture.mStore.search<ESM4::Enchantment>(key);
    ASSERT_TRUE(original);
    EXPECT_EQ(MWWorld::resolveOblivionWornFireDamage(fixture.mStore, *original), 150.f);

    auto unsupported = *original;
    unsupported.mData->mType = 2;
    EXPECT_FALSE(MWWorld::resolveOblivionWornFireDamage(fixture.mStore, unsupported));
    unsupported = *original;
    unsupported.mEffects.front().mDuration = 1;
    EXPECT_FALSE(MWWorld::resolveOblivionWornFireDamage(fixture.mStore, unsupported));
    unsupported = *original;
    unsupported.mEffects.front().mRange = 2;
    EXPECT_FALSE(MWWorld::resolveOblivionWornFireDamage(fixture.mStore, unsupported));
    unsupported = *original;
    unsupported.mEffects.push_back(original->mEffects.front());
    EXPECT_FALSE(MWWorld::resolveOblivionWornFireDamage(fixture.mStore, unsupported));
}

TEST(OblivionCombatMagicStore, EquippedCrusaderRelicsContributeActorValuesAcrossReload)
{
    Fixture fixture;
    const auto gauntlets = record(ESM4::REC_ARMO, 0xecd, sub(ESM::fourCC("ENAM"), bytes(0xdf5u)));
    const auto shield = record(ESM4::REC_ARMO, 0xeca, sub(ESM::fourCC("ENAM"), bytes(0xddcu)));
    const auto entry = [&](std::uint32_t id, unsigned magnitude, unsigned value) {
        return sub(ESM::fourCC("EFID"), bytes(id))
            + sub(ESM::fourCC("EFIT"), bytes(id) + bytes(magnitude) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(value));
    };
    const auto constant = sub(ESM::fourCC("ENIT"), bytes(3u) + bytes(0u) + bytes(0u) + bytes(0u));
    const auto gauntletsEffect = record(ESM4::REC_ENCH, 0xdf5,
        constant + entry(ESM::fourCC("FOSK"), 5, 25) + entry(ESM::fourCC("RSDI"), 50, 63)
            + entry(ESM::fourCC("SHLD"), 7, 43));
    const auto shieldEffect = record(ESM4::REC_ENCH, 0xddc,
        constant + entry(ESM::fourCC("RFLC"), 10, 53) + entry(ESM::fourCC("SHLD"), 8, 43));
    fixture.load("oblivion.esm", {}, {gauntlets, shield, gauntletsEffect, shieldEffect});

    ESM4::RuntimeState state;
    state.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
    state.mPlayer.mCell = ESM::FormKey::content("oblivion.esm", 1);
    state.mPlayer.mRace = ESM::FormKey::content("oblivion.esm", 2);
    state.mPlayer.mClass = ESM::FormKey::content("oblivion.esm", 3);
    auto& values = state.mNativeActorValues.emplace_back();
    values.mActor = state.mPlayer.mReference;
    values.mBase = ESM::FormKey::dynamic("player-base", 1);
    values.mOwner = ESM4::ActorValueOwner::Player;
    values.mPlayerFormValues = {{100, 30, 40, 0}};
    ESM4::RuntimeInventoryItem gloves;
    gloves.mBase = ESM::FormKey::content("oblivion.esm", 0xecd);
    gloves.mCount = 1;
    ESM4::RuntimeInventoryItem shieldItem;
    shieldItem.mBase = ESM::FormKey::content("oblivion.esm", 0xeca);
    shieldItem.mCount = 1;
    const std::array carried{gloves, shieldItem};
    auto equipped = carried;
    equipped.front().mEquippedSlots = ESM4::Armor::TES4_Hands;
    equipped.back().mEquippedSlots = ESM4::Armor::TES4_Shield;
    MWMechanics::OblivionCombatService combat;
    combat.restore(state);
    combat.setPlayerApparelModifiers(carried, fixture.mStore);
    EXPECT_EQ(combat.getPlayerIntegerValue(63), 0);
    EXPECT_EQ(combat.getPlayerIntegerValue(53), 0);
    EXPECT_EQ(combat.getPlayerIntegerValue(43), 0);
    EXPECT_TRUE(ESM4::diseaseTransferSucceeds(combat.getPlayerIntegerValue(63), 0.f, .1f, 7));
    const auto restorationBefore = combat.getPlayerIntegerValue(25);

    combat.setPlayerApparelModifiers(equipped, fixture.mStore);
    EXPECT_EQ(combat.getPlayerIntegerValue(63), 50);
    EXPECT_EQ(combat.getPlayerIntegerValue(53), 10);
    EXPECT_EQ(combat.getPlayerIntegerValue(43), 15);
    EXPECT_EQ(combat.getPlayerIntegerValue(25), restorationBefore + 5);
    EXPECT_FALSE(ESM4::diseaseTransferSucceeds(combat.getPlayerIntegerValue(63), 0.f, .1f, 7));
    combat.capture(state);

    MWMechanics::OblivionCombatService reloaded;
    reloaded.restore(ESM4::RuntimeState::deserializeBinary(state.serializeBinary()));
    EXPECT_EQ(reloaded.getPlayerIntegerValue(63), 0);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(53), 0);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(43), 0);
    reloaded.setPlayerApparelModifiers(equipped, fixture.mStore);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(63), 50);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(53), 10);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(43), 15);
    reloaded.setPlayerApparelModifiers(carried, fixture.mStore);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(63), 0);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(53), 0);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(43), 0);
    EXPECT_EQ(reloaded.getPlayerIntegerValue(25), restorationBefore);
}

TEST(OblivionCombatMagicStore, FortifiedApparelHealthCountsBeforeAdmittingDeath)
{
    Fixture fixture;
    const auto fortify = ESM::fourCC("FOHE");
    const auto armor = record(ESM4::REC_ARMO, 0xecd, sub(ESM::fourCC("ENAM"), bytes(0xdf5u)));
    const auto enchantment = record(ESM4::REC_ENCH, 0xdf5,
        sub(ESM::fourCC("ENIT"), bytes(3u) + bytes(0u) + bytes(0u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(fortify))
            + sub(ESM::fourCC("EFIT"),
                bytes(fortify) + bytes(10u) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(8u)));
    fixture.load("oblivion.esm", {}, { armor, enchantment });
    for (int i = 0; i < ESM4::AV::AttributeCount; ++i)
    {
        ESM::Attribute attribute{};
        attribute.mId = *ESM::Attribute::indexToRefId(i).getIf<ESM::StringRefId>();
        fixture.mStore.getWritable<ESM::Attribute>().insertStatic(attribute);
    }
    for (const auto& id : MWWorld::oblivionSkillIds())
    {
        ESM::Skill skill{};
        skill.mId = *id.getIf<ESM::StringRefId>();
        fixture.mStore.getWritable<ESM::Skill>().insertStatic(skill);
    }
    MWBase::Environment environment;
    environment.setESMStore(fixture.mStore);
    ESM::ReadersCache readers;
    MWWorld::WorldModel model(fixture.mStore, readers);
    environment.setWorldModel(model);
    MWClass::Npc::registerSelf();
    ESM::NPC base{};
    base.blank();
    base.mId = ESM::RefId::stringRefId("Player");
    MWWorld::Player player(fixture.mStore.insertStatic(base));
    ESM::NpcState initial{};
    initial.blank();
    player.getPlayer().getClass().readAdditionalState(player.getPlayer(), initial);

    const auto health = ESM4::AV::Health;
    const ESM4::PlayerDynamicBaseSettings settings{ 2, 1.5f, 5 };
    ESM4::RuntimeActorValues values;
    values.mActor = ESM::FormKey::dynamic("player", 1);
    values.mBase = ESM::FormKey::dynamic("player-base", 1);
    values.mOwner = ESM4::ActorValueOwner::Player;
    values.mPlayerFormValues = {{ 0, 0, 0, 0 }};
    values.mValues[ESM4::AV::Endurance].mBase = 50;
    MWMechanics::OblivionCombatService combat;
    combat.publishPlayerValues(player, values, settings);
    combat.publishPlayerLife(player, { values.mActor, values.mBase, ESM4::ActorLifePhase::Alive, 0, {} });
    ESM4::RuntimeInventoryItem equipped;
    equipped.mBase = ESM::FormKey::content("oblivion.esm", 0xecd);
    equipped.mCount = 1;
    equipped.mEquippedSlots = ESM4::Armor::TES4_Hands;
    combat.setPlayerApparelModifiers({ &equipped, 1 }, fixture.mStore);
    ASSERT_EQ(combat.getPlayerValue(health), 110.f);
    const auto hurt = [&](int amount) {
        combat.executePlayerValueCommand(player, health, ESM4::ActorValueCommand::Mod,
            ESM4::ActorValueCommandSource::Script, -amount, {}, settings, false, { 10, .1f });
    };
    hurt(104);
    EXPECT_EQ(combat.getPlayerValue(health), 6.f);
    EXPECT_EQ(combat.findActorLife(values.mActor)->mPhase, ESM4::ActorLifePhase::Alive);
    EXPECT_FALSE(combat.takeNextDeathEvent());
    hurt(7);
    EXPECT_EQ(combat.findActorLife(values.mActor)->mPhase, ESM4::ActorLifePhase::Dead);
    EXPECT_TRUE(combat.takeNextDeathEvent());
}

TEST(OblivionCombatMagicStore, FlashBoltScrollRequiresCompleteWinningNativeItemAndEffect)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {flashBoltBook(), flashBoltEnchantment(), flashBoltEffect()});
    ASSERT_TRUE(resolveFlashBolt(fixture));
    EXPECT_FLOAT_EQ(resolveFlashBolt(fixture)->mMagnitude, 20.f);
    fixture.load("patch.esp", {"oblivion.esm"}, {flashBoltEnchantment(1)});
    EXPECT_FALSE(resolveFlashBolt(fixture)); // Staff ENCH cannot masquerade as a scroll.
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {flashBoltEnchantment()});
    EXPECT_TRUE(resolveFlashBolt(fixture));
}

TEST(OblivionCombatMagicStore, RestoredScrollFollowsTheSelectedStackIntoReorderedInventory)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, { flashBoltBook(), flashBoltEnchantment(), flashBoltEffect() });
    auto& store = fixture.mStore;
    MWClass::Book::registerSelf();
    ESM::Book book;
    book.blank();
    book.mId = ESM::RefId(ESM::FormId{ 0x888bf, 1 });
    store.insertStatic(book);
    MWWorld::ManualRef scroll(store, book.mId);
    struct Inventory : MWWorld::InventoryStore
    {
        using ContainerStore::addNewStack;
    } loaded, replacement, missing;
    const auto first = loaded.addNewStack(scroll.getPtr(), 1);
    const auto second = loaded.addNewStack(scroll.getPtr(), 2);
    const auto owned = replacement.addNewStack(scroll.getPtr(), 1);
    owned->getCellRef().setOwner(ESM::RefId(ESM::FormId{ 0x876, 1 }));
    const auto firstCopy = replacement.addNewStack(scroll.getPtr(), 1);
    const auto secondCopy = replacement.addNewStack(scroll.getPtr(), 2);
    missing.addNewStack(scroll.getPtr(), 1);
    MWWorld::restoreOblivionScrollSelection(store, loaded, replacement);
    EXPECT_EQ(replacement.getSelectedEnchantItem(), replacement.end());
    loaded.setSelectedEnchantItem(second);
    MWWorld::restoreOblivionScrollSelection(store, loaded, missing);
    EXPECT_EQ(missing.getSelectedEnchantItem(), missing.end());
    MWWorld::restoreOblivionScrollSelection(store, loaded, replacement);
    EXPECT_EQ(replacement.getSelectedEnchantItem(), secondCopy);
    EXPECT_EQ(loaded.getSelectedEnchantItem(), second);
    loaded.setSelectedEnchantItem(first);
    MWWorld::restoreOblivionScrollSelection(store, loaded, replacement);
    EXPECT_EQ(replacement.getSelectedEnchantItem(), firstCopy);
    fixture.load("patch.esp", { "oblivion.esm" }, { flashBoltEnchantment(1) });
    MWWorld::restoreOblivionScrollSelection(store, loaded, missing);
    EXPECT_EQ(missing.getSelectedEnchantItem(), missing.end());
}

TEST(OblivionCombatMagicStore, FlashBoltScrollRejectsUnsupportedShapesAndDeletedSources)
{
    for (const auto& records : std::vector<std::vector<std::string>>{
        {flashBoltBook(0), flashBoltEnchantment(), flashBoltEffect()},
        {flashBoltBook(), flashBoltEnchantment(0, 1), flashBoltEffect()},
        {flashBoltBook(), flashBoltEnchantment(0, 0, 0), flashBoltEffect()},
        {flashBoltBook(), flashBoltEnchantment()}})
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, records);
        EXPECT_FALSE(resolveFlashBolt(fixture));
    }
    Fixture weaker;
    weaker.load("oblivion.esm", {}, {flashBoltBook(), flashBoltEnchantment(0, 0, 10), flashBoltEffect()});
    EXPECT_TRUE(resolveFlashBolt(weaker));
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {flashBoltBook(), flashBoltEnchantment(), flashBoltEffect()});
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_ENCH, 0x5c057, {}, true)});
    EXPECT_FALSE(resolveFlashBolt(fixture));
}

TEST(OblivionCombatMagicStore, ScrollMenuReadsEveryRangeWithoutBypassingCastValidation)
{
    const auto effect = [](unsigned range) {
        return sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("FIDG")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("FIDG")) + bytes(20u)
                + bytes(0u) + bytes(0u) + bytes(range) + bytes(8u));
    };
    const auto enchantment = record(ESM4::REC_ENCH, 0x5c057,
        sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(52u) + bytes(52u) + bytes(0u))
        + effect(2) + effect(1) + effect(0));
    Fixture fixture;
    fixture.load("oblivion.esm", {}, { flashBoltBook(), enchantment, flashBoltEffect() });
    const auto& store = fixture.mStore;
    const auto* book = store.get<ESM4::Book>().search(ESM::FormId{ 0x888bf, 1 });
    ASSERT_NE(book, nullptr);
    const auto* selected = MWWorld::resolveOblivionScrollEnchantment(store, *book);
    ASSERT_NE(selected, nullptr);
    ASSERT_EQ(selected->mEffects.size(), 3u);
    EXPECT_EQ(selected->mEffects[0].mRange, 2u);
    EXPECT_EQ(selected->mEffects[1].mRange, 1u);
    EXPECT_EQ(selected->mEffects[2].mRange, 0u);
    EXPECT_FALSE(MWWorld::supportsOblivionScrollCast(store, *book));
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
}

TEST(OblivionCombatMagicStore, ScrollMenuRequiresWinningScrollAndNonemptyScrollEnchantment)
{
    const auto selected = [](const Fixture& fixture) {
        const auto& store = fixture.mStore;
        const auto* book = store.get<ESM4::Book>().search(ESM::FormId{ 0x888bf, 1 });
        return book && MWWorld::resolveOblivionScrollEnchantment(store, *book);
    };
    for (const auto& records : std::vector<std::vector<std::string>>{
        { flashBoltBook(0), flashBoltEnchantment() }, { flashBoltBook(), flashBoltEnchantment(2) },
        { flashBoltBook() }, { flashBoltBook(), record(ESM4::REC_ENCH, 0x5c057,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(52u) + bytes(52u) + bytes(0u))) } })
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, records);
        EXPECT_FALSE(selected(fixture));
    }
    for (const bool deleteBook : { true, false })
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, { flashBoltBook(), flashBoltEnchantment(), flashBoltEffect() });
        EXPECT_TRUE(selected(fixture));
        fixture.load("patch.esp", { "oblivion.esm" },
            { deleteBook ? record(ESM4::REC_BOOK, 0x888bf, {}, true) : record(ESM4::REC_ENCH, 0x5c057, {}, true) });
        EXPECT_FALSE(selected(fixture));
    }
}

namespace
{
    std::string chameleonBook()
    {
        return record(ESM4::REC_BOOK, 0x84aeb,
            sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
            + sub(ESM::fourCC("ENAM"), bytes(0x5b044u)));
    }
    std::string chameleonEnchantment(unsigned duration = 30, unsigned range = 0)
    {
        return record(ESM4::REC_ENCH, 0x5b044,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(116u) + bytes(116u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("CHML")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("CHML")) + bytes(25u)
                + bytes(0u) + bytes(duration) + bytes(range) + bytes(46u)));
    }
    std::string chameleonDefinition(unsigned flags = 0x0100187a)
    {
        return record(ESM4::REC_MGEF, 0x185c,
            sub(ESM::fourCC("EDID"), std::string("CHML\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(.63f) + bytes(46u)
                + bytes(3u) + bytes(std::int32_t{-1}) + std::string(44, '\0')));
    }
    auto resolveChameleon(const Fixture& fixture)
    {
        const auto* book = fixture.mStore.get<ESM4::Book>().search(ESM::FormId{0x84aeb, 1});
        if (!book) throw std::runtime_error("missing fixture Chameleon scroll");
        return MWWorld::resolveOblivionScrollChameleon(fixture.mStore, *book);
    }
}

TEST(OblivionCombatMagicStore, OriginalChameleonRequiresCompleteRecoverableSelfProfile)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {chameleonBook(), chameleonEnchantment()});
    EXPECT_FALSE(resolveChameleon(fixture));
    fixture.load("patch.esp", {"oblivion.esm"}, {chameleonDefinition()});
    ASSERT_TRUE(resolveChameleon(fixture));
    EXPECT_EQ(*resolveChameleon(fixture), ESM::FormKey::content("Oblivion.esm", 0x5b044));
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {chameleonEnchantment(31)});
    EXPECT_TRUE(resolveChameleon(fixture));
}

TEST(OblivionCombatMagicStore, ChameleonDoesNotSubstituteTargetDamagingOrDeletedEffects)
{
    for (const auto& records : std::vector<std::vector<std::string>>{
        {chameleonBook(), chameleonEnchantment(30, 2), chameleonDefinition()},
        {chameleonBook(), chameleonEnchantment(), chameleonDefinition(0x01001878)},
        {chameleonBook(), chameleonEnchantment(), chameleonDefinition(0x0100197a)}})
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, records);
        EXPECT_FALSE(resolveChameleon(fixture));
    }
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {chameleonBook(), chameleonEnchantment(), chameleonDefinition()});
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_ENCH, 0x5b044, {}, true)});
    EXPECT_FALSE(resolveChameleon(fixture));
}

TEST(OblivionCombatMagicStore, TimedScrollReadinessFollowsDeliveryAndWinningProjectile)
{
    using Effect = ESM4::SpellEffect;
    const auto key = ESM::FormKey::content("Oblivion.esm", 0x888bf);
    for (auto range : { Effect::Target, Effect::Touch })
    {
        Fixture fixture;
        auto& store = fixture.mStore;
        fixture.load("oblivion.esm", {}, { flashBoltBook(), flashBoltEnchantment(0, 3, 10, range), flashBoltEffect() });
        const auto* scroll = store.search<ESM4::Book>(key);
        ASSERT_TRUE(scroll);
        EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(store, *scroll));
        EXPECT_FALSE(MWWorld::supportsOblivionSelfScroll(store, *scroll));
        EXPECT_TRUE(MWWorld::supportsOblivionScrollCast(store, *scroll));
        const auto cast = MWMechanics::resolvePlayerScrollCast(store, *scroll);
        ASSERT_TRUE(cast);
        EXPECT_EQ(cast->mCost, 0);
        EXPECT_EQ(cast->mAimed, range == Effect::Target);
        EXPECT_EQ(cast->mTouch, range == Effect::Touch);
        EXPECT_EQ(bool(MWWorld::altarProjectile(store, key)), range == Effect::Target);
        auto saved = ESM4::TimedMagic{ key, ESM4::MagicOrigin::Scroll, 1, ESM::fourCC("FIDG"),
            ESM4::AV::Health, 5.f, 3.f, 1.f };
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr));
        saved.mMagnitude = 15.f;
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr));
        fixture.load("patch.esp", { "oblivion.esm" }, { record(ESM4::REC_MGEF, 0x1872, {}, true) });
        EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *scroll));
        EXPECT_FALSE(MWWorld::altarProjectile(store, key));
        EXPECT_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr), std::invalid_argument);
    }
}

TEST(OblivionCombatMagicStore, TargetScrollCannotConsumeABookWithoutProjectileArt)
{
    const auto data = bytes(0x21001c75u) + bytes(7.5f) + bytes(8u) + bytes(2u) + bytes(61)
        + std::string(8, '\0') + bytes(1.f) + std::string(32, '\0');
    const auto effect = record(ESM4::REC_MGEF, 0x1872,
        sub(ESM::fourCC("EDID"), std::string("FIDG\0", 5)) + sub(ESM::fourCC("DATA"), data));
    Fixture fixture;
    auto& store = fixture.mStore;
    fixture.load("oblivion.esm", {}, { flashBoltBook(), flashBoltEnchantment(0, 4), effect });
    const auto* book = store.search<ESM4::Book>(ESM::FormKey::content("Oblivion.esm", 0x888bf));
    ASSERT_TRUE(book);
    EXPECT_FALSE(MWWorld::supportsOblivionScrollCast(store, *book));
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
}

TEST(OblivionCombatMagicStore, SelfScrollRequiresEveryEffectAndRestoresFromTheBookAfterConsumption)
{
    const auto book = record(ESM4::REC_BOOK, 0x790b3,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{ 1 }) + bytes(std::int8_t{ -1 }) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x790b4u)));
    const auto effect = [](unsigned code, unsigned value, unsigned area = 0) {
        return sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(100u) + bytes(area) + bytes(5u) + bytes(0u) + bytes(value));
    };
    const auto definition = [](unsigned id, unsigned code, unsigned flags) {
        return record(ESM4::REC_MGEF, id, sub(ESM::fourCC("EDID"), bytes(code) + '\0')
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(1.f) + bytes(0u)
                + bytes(0u) + bytes(-1) + std::string(44, '\0')));
    };
    const auto fortify = ESM::fourCC("FOAT");
    const auto shield = ESM::fourCC("SHLD");
    const auto enchantment = [&](unsigned area) {
        return record(ESM4::REC_ENCH, 0x790b4,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(0u) + bytes(0u) + bytes(0u))
            + effect(fortify, ESM4::AV::Strength) + effect(fortify, ESM4::AV::Endurance)
            + effect(shield, ESM4::AV::Health, area));
    };
    const auto key = ESM::FormKey::content("Oblivion.esm", 0x790b3);
    Fixture fixture;
    auto& store = fixture.mStore;
    fixture.load("oblivion.esm", {}, { book, enchantment(0), definition(0x1001, fortify, 0x101c72) });
    const auto ready = [&] { return MWMechanics::resolvePlayerScrollCast(store, *store.search<ESM4::Book>(key)); };
    ASSERT_TRUE(store.search<ESM4::Book>(key));
    EXPECT_FALSE(ready());
    fixture.load("patch.esp", { "oblivion.esm" }, { definition(0x1002, shield, 0x1001c7a) });
    const auto cast = ready();
    ASSERT_TRUE(cast);
    EXPECT_FALSE(cast->mAimed);
    EXPECT_FALSE(cast->mTouch);
    EXPECT_EQ(cast->mCost, 0);
    const auto* resolved = MWWorld::resolveOblivionTimedScroll(store, *store.search<ESM4::Book>(key));
    ASSERT_TRUE(resolved);
    ESM4::RuntimeActorValues actor;
    actor.mActor = ESM::FormKey::dynamic("player", 1);
    actor.mOwner = ESM4::ActorValueOwner::Player;
    ASSERT_TRUE(ESM4::applyTimedMagic(actor, key, ESM4::MagicOrigin::Scroll, resolved->mEffects));
    ASSERT_EQ(actor.mTimedMagic.size(), 3u);
    for (const auto& saved : actor.mTimedMagic)
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, saved, nullptr));
    auto changed = actor.mTimedMagic.front();
    changed.mActorValue = ESM4::AV::Luck;
    EXPECT_THROW(MWWorld::validatePlayerMagic(store, changed, nullptr), std::invalid_argument);
    changed = actor.mTimedMagic.front();
    changed.mDuration += 1.f;
    EXPECT_THROW(MWWorld::validatePlayerMagic(store, changed, nullptr), std::invalid_argument);
    fixture.load("other.esm", { "oblivion.esm" }, { enchantment(3) });
    EXPECT_FALSE(ready());
    EXPECT_THROW(MWWorld::validatePlayerMagic(store, actor.mTimedMagic.front(), nullptr), std::invalid_argument);
    fixture.load("final.esp", { "oblivion.esm" }, { enchantment(0), definition(0x1001, fortify, 0x101c62) });
    EXPECT_FALSE(ready());
}

TEST(OblivionCombatMagicStore, FrostShellRequiresItsWinningRecoverableSelfEffect)
{
    constexpr auto frostShield = ESM::fourCC("FRSH");
    const auto book = record(ESM4::REC_BOOK, 0x888ef,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x5d22eu)));
    const auto enchantment = [frostShield](unsigned range) {
        return record(ESM4::REC_ENCH, 0x5d22e,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(54u) + bytes(54u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(frostShield))
            + sub(ESM::fourCC("EFIT"), bytes(frostShield) + bytes(10u) + bytes(0u)
                + bytes(30u) + bytes(range) + bytes(62u)));
    };
    const auto effect = record(ESM4::REC_MGEF, 0x187c,
        sub(ESM::fourCC("EDID"), bytes(frostShield) + '\0')
        + sub(ESM::fourCC("DATA"), bytes(0x01001c7au) + bytes(.95f) + bytes(62u)
            + bytes(0u) + bytes(-1) + std::string(44, '\0')));
    const auto key = ESM::FormKey::content("Oblivion.esm", 0x888ef);
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {effect, book, enchantment(0)});
    const auto* scroll = fixture.mStore.get<ESM4::Book>().search(key);
    ASSERT_TRUE(scroll);
    EXPECT_TRUE(MWWorld::supportsOblivionFrostShell(fixture.mStore, *scroll));
    EXPECT_TRUE(MWWorld::supportsOblivionSelfScroll(fixture.mStore, *scroll));
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *scroll));
    const auto ready = MWMechanics::resolvePlayerScrollCast(fixture.mStore, *scroll);
    ASSERT_TRUE(ready);
    EXPECT_FALSE(ready->mAimed);
    EXPECT_FALSE(ready->mTouch);
    EXPECT_EQ(ready->mCost, 0);
    fixture.load("patch.esp", {"oblivion.esm"}, {enchantment(2)});
    EXPECT_FALSE(MWWorld::supportsOblivionSelfScroll(fixture.mStore, *scroll));
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(fixture.mStore, *scroll));
}

namespace
{
    std::string meadPotion(unsigned duration = 60, unsigned attribute = 2, unsigned flags = 0xffffff03)
    {
        auto body = sub(ESM::fourCC("DATA"), bytes(1.f))
            + sub(ESM::fourCC("ENIT"), bytes(2) + bytes(flags));
        for (unsigned av : {1u, attribute})
            body += sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("DRAT")))
                + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("DRAT")) + bytes(1u)
                    + bytes(0u) + bytes(duration) + bytes(0u) + bytes(av));
        body += sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REFA")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("REFA")) + bytes(2u)
                + bytes(0u) + bytes(0u) + bytes(0u) + bytes(10u));
        return record(ESM4::REC_ALCH, 0xb1201, body);
    }

    std::string drainAttributeDefinition(unsigned flags = 0x00101c77)
    {
        return record(ESM4::REC_MGEF, 0x186b,
            sub(ESM::fourCC("EDID"), std::string("DRAT\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(.7f) + bytes(0u)
                + bytes(2u) + bytes(std::int32_t{64}) + std::string(44, '\0')));
    }

    std::string fatigueRestorationDefinition()
    {
        return record(ESM4::REC_MGEF, 0x188b,
            sub(ESM::fourCC("EDID"), std::string("REFA\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(0x01000870u) + bytes(2.f) + bytes(10u)
                + bytes(5u) + bytes(std::int32_t{-1}) + std::string(44, '\0')));
    }

    std::string cheapWinePotion(unsigned restoration = 10, unsigned duration = 120, unsigned lastAttribute = 6)
    {
        auto body = sub(ESM::fourCC("DATA"), bytes(1.f))
            + sub(ESM::fourCC("ENIT"), bytes(2) + bytes(0xffffff03u));
        // Instant restoration precedes the three timed drains.
        for (const auto& effect : std::array{std::array{ESM::fourCC("REFA"), restoration, 0u, 10u},
                 std::array{ESM::fourCC("DRAT"), 5u, duration, 3u},
                 std::array{ESM::fourCC("DRAT"), 5u, duration, 1u},
                 std::array{ESM::fourCC("DRAT"), 10u, duration, lastAttribute}})
            body += sub(ESM::fourCC("EFID"), bytes(effect[0]))
                + sub(ESM::fourCC("EFIT"), bytes(effect[0]) + bytes(effect[1])
                    + bytes(0u) + bytes(effect[2]) + bytes(0u) + bytes(effect[3]));
        return record(ESM4::REC_ALCH, 0x37f7f, body);
    }

    auto resolveMead(const Fixture& fixture)
    {
        const auto* potion = fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{0xb1201, 1});
        if (!potion) throw std::runtime_error("missing fixture Mead");
        return MWWorld::resolveOblivionPotionAttributes(fixture.mStore, *potion);
    }
}

TEST(OblivionCombatMagicStore, OriginalMeadRequiresAllThreeEffectsAndTheirWinningDefinitions)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {meadPotion()});
    EXPECT_FALSE(resolveMead(fixture));
    fixture.load("patch.esp", {"oblivion.esm"}, {drainAttributeDefinition(), fatigueRestorationDefinition()});
    const auto resolved = resolveMead(fixture);
    ASSERT_TRUE(resolved);
    EXPECT_EQ(resolved->mPotion, ESM::FormKey::content("Oblivion.esm", 0xb1201));
    EXPECT_FLOAT_EQ(resolved->mDuration, 60.f);
    EXPECT_EQ(resolved->mModifiers, (std::vector<ESM4::PotionAttributeModifier>{{1, -1.f}, {2, -1.f}}));
    const auto* potion = fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{0xb1201, 1});
    ASSERT_NE(potion, nullptr);
    EXPECT_FALSE(MWWorld::resolveOblivionPotionRestoration(fixture.mStore, *potion));
    const auto previous = *potion;
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {record(ESM4::REC_ALCH, 0xb1201, {}, true)});
    EXPECT_EQ(fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{0xb1201, 1}), nullptr);
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, previous));
}

TEST(OblivionCombatMagicStore, OriginalCheapWineAdmitsAllFourEffectsWithThreeIndependentAttributeContributions)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {cheapWinePotion(), drainAttributeDefinition(), fatigueRestorationDefinition()});
    const auto* potion = fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{0x37f7f, 1});
    ASSERT_NE(potion, nullptr);
    const auto profile = MWWorld::resolveOblivionPotionAttributes(fixture.mStore, *potion);
    ASSERT_TRUE(profile);
    EXPECT_EQ(profile->mPotion, ESM::FormKey::content("Oblivion.esm", 0x37f7f));
    EXPECT_FLOAT_EQ(profile->mDuration, 120.f);
    EXPECT_EQ(profile->mModifiers,
        (std::vector<ESM4::PotionAttributeModifier>{{3, -5.f}, {1, -5.f}, {6, -10.f}}));
    EXPECT_FALSE(MWWorld::resolveOblivionPotionRestoration(fixture.mStore, *potion));
    const auto previous = *potion;
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_ALCH, 0x37f7f, {}, true)});
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, previous));
}

TEST(OblivionCombatMagicStore, OriginalPersonalityPotionsRequireTheWinningFortifyDefinition)
{
    constexpr auto fortify = ESM::fourCC("FOAT");
    constexpr auto forms = std::array{0x92f4u, 0x98478u, 0x92f5u};
    constexpr auto magnitudes = std::array{10u, 15u, 20u};
    std::vector<std::string> potions;
    for (std::size_t i = 0; i < forms.size(); ++i)
        potions.push_back(record(ESM4::REC_ALCH, forms[i],
            sub(ESM::fourCC("DATA"), bytes(0.5f))
                + sub(ESM::fourCC("ENIT"), bytes(134u) + bytes(0u))
                + sub(ESM::fourCC("EFID"), bytes(fortify))
                + sub(ESM::fourCC("EFIT"), bytes(fortify) + bytes(magnitudes[i])
                    + bytes(0u) + bytes(30u) + bytes(0u) + bytes(6u))));

    const auto getPotion = [](const Fixture& fixture, unsigned id) -> const ESM4::Potion& {
        const auto* potion = fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{id, 1});
        if (!potion) throw std::runtime_error("missing fixture Potion of Personality");
        return *potion;
    };
    Fixture missing;
    missing.load("oblivion.esm", {}, potions);
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(missing.mStore, getPotion(missing, forms.back())));

    potions.push_back(record(ESM4::REC_MGEF, 0x1875,
        sub(ESM::fourCC("EDID"), std::string("FOAT\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(0x00101c72u) + bytes(0.6f) + bytes(0u)
                + bytes(5u) + bytes(std::int32_t{-1}) + std::string(44, '\0'))));
    Fixture fixture;
    fixture.load("oblivion.esm", {}, potions);
    for (std::size_t i = 0; i < forms.size(); ++i)
    {
        const auto& potion = getPotion(fixture, forms[i]);
        const auto result = MWWorld::resolveOblivionPotionAttributes(fixture.mStore, potion);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->mPotion, ESM::FormKey::content("Oblivion.esm", forms[i]));
        EXPECT_FLOAT_EQ(result->mDuration, 30.f);
        EXPECT_EQ(result->mModifiers, (std::vector<ESM4::PotionAttributeModifier>{{6, float(magnitudes[i])}}));
        EXPECT_FALSE(MWWorld::resolveOblivionPotionRestoration(fixture.mStore, potion));
    }

    auto alternate = getPotion(fixture, forms.front());
    auto& effect = alternate.mEffects.front();
    effect.mMagnitude = 12;
    effect.mDuration = 45;
    const auto custom = MWWorld::resolveOblivionPotionAttributes(fixture.mStore, alternate);
    ASSERT_TRUE(custom);
    EXPECT_EQ(custom->mDuration, 45.f);
    EXPECT_EQ(custom->mModifiers, (std::vector<ESM4::PotionAttributeModifier>{{6, 12.f}}));
    effect.mDuration = 0;
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, alternate));
    effect.mDuration = 45;
    effect.mMagnitude = 0;
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, alternate));

    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_MGEF, 0x1875, {}, true)});
    EXPECT_FALSE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, getPotion(fixture, forms.back())));
}

TEST(OblivionCombatMagicStore, DrinkAcceptsAuthoredRestorationLifetimeAndAttribute)
{
    for (const auto& wine : {cheapWinePotion(9), cheapWinePotion(10, 119), cheapWinePotion(10, 120, 5)})
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, {wine, drainAttributeDefinition(), fatigueRestorationDefinition()});
        const auto* potion = fixture.mStore.get<ESM4::Potion>().search(ESM::FormId{0x37f7f, 1});
        ASSERT_NE(potion, nullptr);
        EXPECT_TRUE(MWWorld::resolveOblivionPotionAttributes(fixture.mStore, *potion));
        EXPECT_FALSE(MWWorld::resolveOblivionPotionRestoration(fixture.mStore, *potion));
    }
}

TEST(OblivionCombatMagicStore, DrinkRejectsDuplicateAttributesZeroLifetimeWrongFlagsAndRecoverySemantics)
{
    for (const auto& records : std::vector<std::vector<std::string>>{
        {meadPotion(0), drainAttributeDefinition(), fatigueRestorationDefinition()},
        {meadPotion(60, 1), drainAttributeDefinition(), fatigueRestorationDefinition()},
        {meadPotion(60, 2, 1), drainAttributeDefinition(), fatigueRestorationDefinition()},
        {meadPotion(), drainAttributeDefinition(0x00101c75), fatigueRestorationDefinition()}})
    {
        Fixture fixture;
        fixture.load("oblivion.esm", {}, records);
        EXPECT_FALSE(resolveMead(fixture));
    }
}

namespace
{
    std::string welkynd(std::uint32_t id = 0x191, bool scripted = false, std::string name = "WelkyndStone")
    {
        auto data = sub(ESM::fourCC("EDID"), name + '\0')
            + sub(ESM::fourCC("DATA"), bytes(50u) + bytes(1.f));
        if (scripted) data += sub(ESM::fourCC("SCRI"), bytes(0x123u));
        return record(ESM4::REC_MISC, id, data);
    }

    bool supportedStone(const Fixture& fixture, ESM::FormId id = {0x191, 1})
    {
        const auto* item = fixture.mStore.get<ESM4::MiscItem>().search(id);
        return item && MWWorld::ayleidStone(fixture.mStore, *item) == MWWorld::AyleidStone::Welkynd;
    }
}

TEST(OblivionMiscConsumableStore, OriginalBuiltinRoleUsesStableContentIdentityAndWinningMetadata)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {welkynd()});
    ASSERT_TRUE(supportedStone(fixture));
    // Native special-item role survives ordinary presentation overrides.
    fixture.load("patch.esp", {"oblivion.esm"}, {welkynd(0x191, false, "ChangedDisplayEditorId")});
    EXPECT_TRUE(supportedStone(fixture));
}

TEST(OblivionMiscConsumableStore, DisplayNameAndLocalIdDoNotGrantAnotherContentFileTheBuiltinRole)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {welkynd(0x192)});
    EXPECT_FALSE(supportedStone(fixture, {0x192, 1}));
    fixture.load("other.esm", {}, {welkynd()});
    EXPECT_FALSE(supportedStone(fixture, {0x191, 3}));
}

TEST(OblivionMiscConsumableStore, ScriptedProfileAndDeletedWinningSourceDoNotPartiallyUse)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {welkynd(0x191, true)});
    EXPECT_FALSE(supportedStone(fixture));
    fixture.load("patch.esp", {"oblivion.esm"}, {welkynd()});
    ASSERT_TRUE(supportedStone(fixture));
    const auto previous = *fixture.mStore.get<ESM4::MiscItem>().search(ESM::FormId{0x191, 1});
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {record(ESM4::REC_MISC, 0x191, {}, true)});
    EXPECT_FALSE(supportedStone(fixture));
    EXPECT_EQ(MWWorld::ayleidStone(fixture.mStore, previous), MWWorld::AyleidStone::Other);
}

TEST(OblivionMiscConsumableStore, VarlaStonesUseTheWinningUnscriptedMasterRecord)
{
    using MWWorld::AyleidStone;
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {welkynd(0x194), welkynd(0x1e6fc, false, "VarlaStone")});
    const auto stone = [&](ESM::FormId id) {
        const auto* item = fixture.mStore.get<ESM4::MiscItem>().search(id);
        return item ? MWWorld::ayleidStone(fixture.mStore, *item) : AyleidStone::Other;
    };
    EXPECT_EQ(stone({0x194, 1}), AyleidStone::Varla);
    EXPECT_FALSE(supportedStone(fixture, {0x194, 1}));
    EXPECT_EQ(stone({0x1e6fc, 1}), AyleidStone::Other);
    fixture.load("other.esm", {}, {welkynd(0x194, false, "VarlaStone")});
    ASSERT_NE(fixture.mStore.get<ESM4::MiscItem>().search(ESM::FormId{0x194, 3}), nullptr);
    EXPECT_EQ(stone({0x194, 3}), AyleidStone::Other);
    fixture.load("patch.esp", {"oblivion.esm"}, {welkynd(0x194, true, "VarlaStone")});
    EXPECT_EQ(stone({0x194, 1}), AyleidStone::Other);
}

namespace
{
    std::string starOfWest(std::uint32_t id = 0x47ade, std::uint32_t magnitude = 100,
        std::uint32_t type = 2)
    {
        const auto spit = bytes(type) + bytes(0u) + bytes(4u) + bytes(0x0b2fbd01u);
        const auto efit = bytes(ESM::fourCC("ABFA")) + bytes(magnitude) + bytes(0u)
            + bytes(0u) + bytes(1u) + bytes(10u);
        return record(ESM4::REC_SPEL, id, sub(ESM::fourCC("SPIT"), spit)
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("ABFA"))) + sub(ESM::fourCC("EFIT"), efit));
    }

    std::string absorbFatigueEffect()
    {
        const auto data = bytes(0x01003825u) + bytes(6.f) + bytes(10u) + bytes(5u) + bytes(64)
            + std::string(44, '\0');
        return record(ESM4::REC_MGEF, 0x8ca, sub(ESM::fourCC("EDID"), std::string("ABFA\0", 5))
            + sub(ESM::fourCC("DATA"), data));
    }

    const ESM4::Spell& loadedStar(const Fixture& fixture)
    {
        return *fixture.mStore.get<ESM4::Spell>().search(ESM::FormId{0x47ade, 1});
    }
}

TEST(OblivionCombatMagicStore, OriginalGreaterPowerHasZeroCostAndDoesNotRequireMasterRestoration)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {starOfWest(), absorbFatigueEffect()});
    ASSERT_TRUE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, loadedStar(fixture)));
    const auto description = MWWorld::describeOblivionSpell(fixture.mStore, loadedStar(fixture), {}, 0);
    ASSERT_TRUE(description.mCost);
    EXPECT_FLOAT_EQ(*description.mCost, 0.f);
    // The original upper flag bytes contain padding; only the defined byte is semantic.
    auto copied = loadedStar(fixture);
    copied.mData->mFlags = 1;
    EXPECT_TRUE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, copied));
    copied.mData->mType = 0;
    EXPECT_FALSE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, copied));
    copied = loadedStar(fixture);
    copied.mFormKey = ESM::FormKey::content("other.esm", 0x47ade);
    EXPECT_TRUE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, copied));
}

TEST(OblivionCombatMagicStore, GreaterPowerUsesChangedMagnitudeAndRejectsDeletedDefinition)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {starOfWest(), absorbFatigueEffect()});
    fixture.load("patch.esp", {"oblivion.esm"}, {starOfWest(0x47ade, 101)});
    EXPECT_TRUE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, loadedStar(fixture)));
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {starOfWest(),
        record(ESM4::REC_MGEF, 0x8ca, {}, true)});
    EXPECT_FALSE(MWWorld::supportsOblivionStarOfWest(fixture.mStore, loadedStar(fixture)));
}

TEST(OblivionCombatMagicStore, PilgrimsGraceUsesEightSelfEffectsAndRequiresSavedDailyUse)
{
    const auto effectCode = ESM::fourCC("FOAT");
    const auto definition = bytes(0x00101c72u) + bytes(0.6f) + bytes(0u) + bytes(5u) + bytes(-1)
        + std::string(44, '\0');
    auto spell = sub(ESM::fourCC("SPIT"), bytes(2u) + bytes(0u) + bytes(4u) + bytes(1u));
    for (std::uint32_t attribute = 0; attribute < 8; ++attribute)
    {
        const auto effect = bytes(effectCode) + bytes(10u) + bytes(0u) + bytes(300u) + bytes(0u) + bytes(attribute);
        spell += sub(ESM::fourCC("EFID"), bytes(effectCode)) + sub(ESM::fourCC("EFIT"), effect);
    }

    Fixture fixture;
    const auto key = ESM::FormKey::content("Oblivion.esm", 0x014d23);
    fixture.load("oblivion.esm", {},
        { record(ESM4::REC_MGEF, 0x1886,
              sub(ESM::fourCC("EDID"), std::string("FOAT\0", 5))
                  + sub(ESM::fourCC("FULL"), std::string("Fortify Attribute\0", 18)) + sub(ESM::fourCC("DATA"), definition)),
            record(ESM4::REC_SPEL, key.localId(), spell) });
    const auto* power = fixture.mStore.search<ESM4::Spell>(key);
    ASSERT_NE(power, nullptr);
    ASSERT_TRUE(MWWorld::supportsOblivionPilgrimsGrace(fixture.mStore, *power));
    Oblivion::Ui::EffectLabels labels;
    labels.mAttribute = "Attribute:";
    labels.mAttributes[ESM4::AV::Agility] = "Agility";
    const auto display = MWWorld::describeOblivionSpell(fixture.mStore, *power, {}, 0, labels);
    ASSERT_TRUE(display.mCost);
    EXPECT_FLOAT_EQ(*display.mCost, 0.f);
    EXPECT_NE(display.mDescription.find("Fortify Agility"), std::string::npos);
    labels.mAttributes[ESM4::AV::Agility] = "AGI";
    const auto changed = MWWorld::describeOblivionSpell(fixture.mStore, *power, {}, 0, labels);
    EXPECT_NE(changed.mDescription.find("Fortify AGI"), std::string::npos);
    EXPECT_EQ(changed.mDescription.find("Agility"), std::string::npos);
    auto duplicate = *power;
    duplicate.mEffects.back().mActorValue = duplicate.mEffects.front().mActorValue;
    EXPECT_FALSE(MWWorld::supportsOblivionPilgrimsGrace(fixture.mStore, duplicate));

    ESM4::RuntimeState state;
    auto& values = state.mNativeActorValues.emplace_back();
    values.mFortifyEffects.push_back({ key, 0, 10.f, 299.f });
    EXPECT_THROW(MWWorld::validateOblivionFortifyEffects(fixture.mStore, state), std::invalid_argument);
    values.mUsedPowers.push_back({ key, 50. });
    EXPECT_NO_THROW(MWWorld::validateOblivionFortifyEffects(fixture.mStore, state));
    values.mFortifyEffects.front().mRemaining = 301.f;
    EXPECT_THROW(MWWorld::validateOblivionFortifyEffects(fixture.mStore, state), std::invalid_argument);
}

TEST(OblivionCombatMagicStore, XeddefenEmbraceUsesIndependentFortifyAndScriptDurations)
{
    const auto fortify = ESM::fourCC("FOHE");
    const auto script = ESM::fourCC("SEFF");
    const auto definition = bytes(0x01001c72u) + bytes(0.14f) + bytes(8u) + bytes(5u) + bytes(-1)
        + std::string(8, '\0') + bytes(1.f) + std::string(32, '\0');
    const auto authored = sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(88u) + bytes(2u) + bytes(0u))
        + sub(ESM::fourCC("EFID"), bytes(fortify))
        + sub(ESM::fourCC("EFIT"), bytes(fortify) + bytes(30u) + bytes(12u) + bytes(30u) + bytes(2u) + bytes(8u))
        + sub(ESM::fourCC("EFID"), bytes(script))
        + sub(ESM::fourCC("EFIT"), bytes(script) + bytes(0u) + bytes(12u) + bytes(3u) + bytes(2u) + bytes(8u))
        + sub(ESM::fourCC("SCIT"), bytes(0x01706cu) + bytes(5u) + bytes(0u) + bytes(0u));
    Fixture fixture;
    fixture.load("oblivion.esm", {},
        { record(ESM4::REC_MGEF, 0x1877, sub(ESM::fourCC("EDID"), std::string("FOHE\0", 5))
              + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\restoration.NIF") + '\0')
              + sub(ESM::fourCC("DATA"), definition)),
          record(ESM4::REC_SPEL, 0x01706a, authored) });
    const auto* spell = fixture.mStore.search<ESM4::Spell>(ESM::FormKey::content("Oblivion.esm", 0x01706a));
    ASSERT_NE(spell, nullptr);
    const auto* timed = MWWorld::resolveOblivionXeddefenEmbraceScript(*spell);
    ASSERT_NE(timed, nullptr);
    EXPECT_EQ(timed->mDuration, 3u);
    const auto projectile = MWWorld::resolveOblivionScriptedUtilitySpell(fixture.mStore, *spell);
    ASSERT_TRUE(projectile);
    EXPECT_EQ(projectile->mEffectCode, fortify);
    EXPECT_EQ(projectile->mMagnitude, 30.f);

    ESM4::RuntimeState state;
    auto& actor = state.mNativeActorValues.emplace_back();
    actor.mOwner = ESM4::ActorValueOwner::NonPlayer;
    actor.mFortifyEffects.push_back({ spell->mFormKey, 8, 30.f, 29.f });
    EXPECT_NO_THROW(MWWorld::validateOblivionFortifyEffects(fixture.mStore, state));
    actor.mFortifyEffects.front().mRemaining = 31.f;
    EXPECT_THROW(MWWorld::validateOblivionFortifyEffects(fixture.mStore, state), std::invalid_argument);
}

namespace
{
    std::string charmDefinition(std::uint32_t flags = 0x01000c62)
    {
        const auto data = bytes(flags) + bytes(.2f) + bytes(6u) + bytes(3u) + bytes(64)
            + bytes(1u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
        return record(ESM4::REC_MGEF, 0x5e1d6,
            sub(ESM::fourCC("EDID"), std::string("CHRM\0", 5)) + sub(ESM::fourCC("DATA"), data)
            + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\illusion.NIF") + '\0'));
    }
}

TEST(OblivionMagicContent, VoiceOfEmperorRequiresCompleteWinningOriginalPowerAndEffect)
{
    const auto makeSpell = [](std::uint32_t magnitude, std::uint32_t duration) {
        const auto efit = bytes(ESM::fourCC("CHRM")) + bytes(magnitude) + bytes(0u)
            + bytes(duration) + bytes(2u) + bytes(6u);
        return record(ESM4::REC_SPEL, 0x47add,
            sub(ESM::fourCC("SPIT"), bytes(2u) + bytes(0u) + bytes(1u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("CHRM"))) + sub(ESM::fourCC("EFIT"), efit));
    };
    const auto key = ESM::FormKey::content("oblivion.esm", 0x47add);
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {charmDefinition(), makeSpell(30, 30)});
    const auto* power = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_NE(power, nullptr);
    const auto resolved = MWWorld::resolveOblivionVoiceOfEmperor(fixture.mStore, *power);
    ASSERT_TRUE(resolved);
    EXPECT_EQ(resolved->mEffectCode, ESM::fourCC("CHRM"));
    EXPECT_EQ(resolved->mMagnitude, 30);
    EXPECT_EQ(resolved->mProjectileSpeedFactor, 1);
    EXPECT_EQ(resolved->mModel, "MagicEffects\\illusion.NIF");
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, *power, {}, 50).mCost, 0.f);
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(30, 31)});
    EXPECT_TRUE(MWWorld::resolveOblivionVoiceOfEmperor(fixture.mStore,
        *fixture.mStore.get<ESM4::Spell>().search(key)));
    Fixture wrongDefinition;
    wrongDefinition.load("oblivion.esm", {}, {charmDefinition(0x01000c63), makeSpell(30, 30)});
    EXPECT_FALSE(MWWorld::resolveOblivionVoiceOfEmperor(wrongDefinition.mStore,
        *wrongDefinition.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionMagicContent, DementiaBlessingUsesWinningAreaDemoralize)
{
    constexpr auto demoralize = ESM::fourCC("DEMO");
    const auto definition = bytes(0x41001c66u) + bytes(.49f) + bytes(34u) + bytes(3u) + bytes(64)
        + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
    const auto makePower = [&](std::uint32_t area) {
        return record(ESM4::REC_SPEL, 0x8f024,
            sub(ESM::fourCC("SPIT"), bytes(2u) + bytes(0u) + bytes(0u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(demoralize))
            + sub(ESM::fourCC("EFIT"), bytes(demoralize) + bytes(50u) + bytes(area)
                + bytes(10u) + bytes(2u) + bytes(34u)));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {},
        {record(ESM4::REC_MGEF, 0x5c021,
             sub(ESM::fourCC("EDID"), std::string("DEMO\0", 5)) + sub(ESM::fourCC("DATA"), definition)
             + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\illusion.NIF") + '\0')),
            makePower(30)});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x8f024);
    const auto* spell = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_NE(spell, nullptr);
    const auto flight = MWWorld::resolveOblivionDementiaBlessing(fixture.mStore, *spell);
    ASSERT_TRUE(flight);
    EXPECT_EQ(flight->mEffectCode, demoralize);
    EXPECT_FLOAT_EQ(flight->mMagnitude, 50.f);
    EXPECT_EQ(flight->mResistanceActorValue, 64);
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, *spell, {}, 50).mCost, 0.f);

    fixture.load("patch.esp", {"oblivion.esm"}, {makePower(0)});
    EXPECT_FALSE(MWWorld::resolveOblivionDementiaBlessing(
        fixture.mStore, *fixture.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionMagicContent, BeguileScrollFollowsWinningTouchAndAreaCharmDelivery)
{
    constexpr auto charm = ESM::fourCC("CHRM");
    const auto enchantment = [&](std::uint32_t duration, std::uint32_t range, unsigned area = 0) {
        return record(ESM4::REC_ENCH, 0x148af,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(291u) + bytes(291u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(charm))
            + sub(ESM::fourCC("EFIT"), bytes(charm) + bytes(30u) + bytes(area)
                + bytes(duration) + bytes(range) + bytes(6u)));
    };
    const auto book = record(ESM4::REC_BOOK, 0x150b9,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x148afu)));
    const auto key = ESM::FormKey::content("oblivion.esm", 0x150b9);
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {charmDefinition(), enchantment(20, 2), book});
    const auto* scroll = fixture.mStore.get<ESM4::Book>().search(key);
    ASSERT_TRUE(scroll);
    const auto resolved = MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *scroll);
    ASSERT_TRUE(resolved);
    const auto ready = MWMechanics::resolvePlayerScrollCast(fixture.mStore, *scroll);
    ASSERT_TRUE(ready);
    EXPECT_TRUE(ready->mAimed);
    EXPECT_FALSE(ready->mTouch);
    EXPECT_EQ(resolved->mEffectCode, charm);
    EXPECT_FLOAT_EQ(resolved->mMagnitude, 30.f);
    EXPECT_EQ(resolved->mResistanceActorValue, 64);
    fixture.load("patch.esp", {"oblivion.esm"}, {enchantment(30, 2)});
    EXPECT_TRUE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *scroll));
    fixture.load("other.esm", {"oblivion.esm"}, {enchantment(20, 2, 20)});
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *scroll));
    const auto area = MWMechanics::resolvePlayerScrollCast(fixture.mStore, *scroll);
    ASSERT_TRUE(area);
    EXPECT_TRUE(area->mAimed);
    EXPECT_TRUE(MWWorld::altarProjectile(fixture.mStore, key));
    fixture.load("final.esp", {"oblivion.esm", "patch.esp"}, {enchantment(20, 1)});
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *scroll));
    EXPECT_FALSE(MWWorld::altarProjectile(fixture.mStore, key));
    const auto touch = MWMechanics::resolvePlayerScrollCast(fixture.mStore, *scroll);
    ASSERT_TRUE(touch);
    EXPECT_TRUE(touch->mTouch);
    EXPECT_FALSE(touch->mAimed);
    EXPECT_EQ(touch->mCost, 0);
}

TEST(OblivionMagicContent, BeguileCharmKeepsTheScrollSourceAndUsesItsOwnExpiration)
{
    ESM4::RuntimeReferenceState recipient;
    recipient.mKey = ESM::FormKey::content("oblivion.esm", 0x2f082);
    MWWorld::OblivionCharm charm{ESM::FormKey::content("oblivion.esm", 0x150b9),
        ESM::FormKey::dynamic("player", 1), 24.f, 19.f};
    MWWorld::writeOblivionCharm(recipient, charm);
    EXPECT_EQ(MWWorld::readOblivionCharms(recipient), std::vector{charm});
    ESM4::RuntimeState state;
    state.mReferences.push_back(recipient);
    EXPECT_EQ(MWWorld::oblivionCharmModifier(&state.mReferences.front(), charm.mCaster), 24);
    auto other = charm;
    other.mSource = ESM::FormKey::content("alternate.esp", 0x200);
    other.mMagnitude = 10;
    MWWorld::writeOblivionCharm(state.mReferences.front(), other);
    charm.mElapsed = 0;
    MWWorld::writeOblivionCharm(state.mReferences.front(), charm);
    EXPECT_EQ(MWWorld::readOblivionCharms(state.mReferences.front()).size(), 2u);
    EXPECT_EQ(MWWorld::oblivionCharmModifier(&state.mReferences.front(), charm.mCaster), 34);
}

TEST(OblivionMagicContent, CaptivateUsesTheWinningTouchSpellAndManualCost)
{
    constexpr auto charm = ESM::fourCC("CHRM");
    const auto makeSpell = [charm](std::uint32_t range) {
        return record(ESM4::REC_SPEL, 0x1c4ad,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(18u) + bytes(0u) + bytes(0x101u))
            + sub(ESM::fourCC("EFID"), bytes(charm))
            + sub(ESM::fourCC("EFIT"), bytes(charm) + bytes(10u) + bytes(0u) + bytes(10u) + bytes(range) + bytes(6u)));
    };
    const auto key = ESM::FormKey::content("oblivion.esm", 0x1c4ad);
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {charmDefinition(), makeSpell(1),
        floatSetting(0x6c64c, "fMagicCasterSkillCostBase", .2f)});
    const auto* spell = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_TRUE(spell);
    EXPECT_TRUE(MWWorld::supportsOblivionCaptivate(fixture.mStore, *spell));
    const auto description = MWWorld::describeOblivionSpell(fixture.mStore, *spell, {0, 0, 0, 30, 0, 0}, 50);
    ASSERT_TRUE(description.mCost);
    EXPECT_GE(*description.mCost, 18.f);
    EXPECT_LT(*description.mCost, 19.f);
    EXPECT_FALSE(MWWorld::resolveOblivionVoiceOfEmperor(fixture.mStore, *spell));
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(2)});
    EXPECT_FALSE(MWWorld::supportsOblivionCaptivate(fixture.mStore,
        *fixture.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionMagicContent, CharmRejectsInvalidNumbersBeforeContentValidation)
{
    ESM4::RuntimeReferenceState recipient;
    const auto player = ESM::FormKey::dynamic("player", 1);
    const MWWorld::OblivionCharm charm{ESM::FormKey::content("oblivion.esm", 0x1c4ad), player, 8.8f, 9.5f};
    MWWorld::writeOblivionCharm(recipient, charm);
    EXPECT_EQ(MWWorld::readOblivionCharms(recipient), std::vector{charm});
    auto invalid = charm;
    invalid.mElapsed = -1.f;
    EXPECT_THROW(MWWorld::writeOblivionCharm(recipient, invalid), std::invalid_argument);
    invalid = charm;
    invalid.mMagnitude = 0.f;
    EXPECT_THROW(MWWorld::writeOblivionCharm(recipient, invalid), std::invalid_argument);
    EXPECT_EQ(MWWorld::readOblivionCharms(recipient), std::vector{charm});
}

TEST(OblivionMagicContent, SnowballSpellAndScrollLoadTheWinningFrostProjectile)
{
    constexpr auto frost = ESM::fourCC("FRDG");
    const auto effect = bytes(frost) + bytes(10u) + bytes(0u) + bytes(0u) + bytes(2u) + bytes(8u);
    const auto effects = sub(ESM::fourCC("EFID"), bytes(frost)) + sub(ESM::fourCC("EFIT"), effect);
    const auto spell = record(ESM4::REC_SPEL, 0xa97ea,
        sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(17u) + bytes(0u) + bytes(0u)) + effects);
    const auto enchantment = record(ESM4::REC_ENCH, 0x5d225,
        sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(21u) + bytes(21u) + bytes(0u)) + effects);
    const auto scroll = record(ESM4::REC_BOOK, 0x888e6,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x5d225u)));
    const auto definition = record(ESM4::REC_MGEF, 0x187b,
        sub(ESM::fourCC("EDID"), std::string("FRDG\0", 5))
        + sub(ESM::fourCC("DATA"), bytes(0x07001c75u) + bytes(7.4f) + bytes(8u) + bytes(2u) + bytes(62)
            + bytes(3u) + bytes(0u) + bytes(1.f) + std::string(32, '\0'))
        + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\frostCloud.NIF") + '\0'));
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {spell, enchantment, scroll, definition});
    const auto* loadedSpell = fixture.mStore.get<ESM4::Spell>().search(ESM::FormKey::content("oblivion.esm", 0xa97ea));
    const auto* loadedScroll = fixture.mStore.get<ESM4::Book>().search(ESM::FormKey::content("oblivion.esm", 0x888e6));
    ASSERT_NE(loadedSpell, nullptr);
    ASSERT_NE(loadedScroll, nullptr);
    for (const auto& projectile : {MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore, *loadedSpell),
             MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *loadedScroll)})
    {
        ASSERT_TRUE(projectile);
        EXPECT_EQ(projectile->mEffectCode, frost);
        EXPECT_FLOAT_EQ(projectile->mMagnitude, 10.f);
        EXPECT_EQ(projectile->mResistanceActorValue, 62);
        EXPECT_EQ(projectile->mModel, "MagicEffects\\frostCloud.NIF");
    }
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_MGEF, 0x187b, {}, true)});
    EXPECT_FALSE(MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore, *loadedSpell));
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *loadedScroll));
}

TEST(OblivionMagicContent, SeverMagickaLoadsTheWinningTouchDamage)
{
    constexpr auto damage = ESM::fourCC("DGSP");
    const auto enchantment = [&](std::uint32_t range) {
        const auto effect = bytes(damage) + bytes(30u) + bytes(0u) + bytes(0u) + bytes(range) + bytes(9u);
        return record(ESM4::REC_ENCH, 0x5c001,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(19u) + bytes(19u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(damage)) + sub(ESM::fourCC("EFIT"), effect));
    };
    const auto scroll = record(ESM4::REC_BOOK, 0x88883,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x5c001u)));
    const auto definition = record(ESM4::REC_MGEF, 0x1866,
        sub(ESM::fourCC("EDID"), std::string("DGSP\0", 5))
        + sub(ESM::fourCC("DATA"), bytes(0x01001475u) + bytes(2.45f) + bytes(9u) + bytes(2u) + bytes(64)
            + std::string(44, '\0')));
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {enchantment(1), scroll, definition});
    const auto* loaded = fixture.mStore.get<ESM4::Book>().search(ESM::FormKey::content("oblivion.esm", 0x88883));
    ASSERT_NE(loaded, nullptr);
    const auto* touch = MWWorld::resolveOblivionTouchMagickaDamageScroll(fixture.mStore, *loaded);
    ASSERT_NE(touch, nullptr);
    EXPECT_EQ(touch->mId, damage);
    EXPECT_EQ(touch->mMagnitude, 30);
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *loaded));
    fixture.load("patch.esp", {"oblivion.esm"}, {enchantment(2)});
    EXPECT_EQ(MWWorld::resolveOblivionTouchMagickaDamageScroll(fixture.mStore, *loaded), nullptr);
}

TEST(OblivionMagicContent, ElevateMagickaUsesTheEffectDefinitionsMagickaAssociation)
{
    constexpr auto fortify = ESM::fourCC("FOSP");
    const auto effect = bytes(fortify) + bytes(20u) + bytes(0u) + bytes(10u) + bytes(2u) + bytes(8u);
    const auto enchantment = record(ESM4::REC_ENCH, 0x8875,
        sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(10u) + bytes(10u) + bytes(0u))
        + sub(ESM::fourCC("EFID"), bytes(fortify)) + sub(ESM::fourCC("EFIT"), effect));
    const auto scroll = record(ESM4::REC_BOOK, 0x8874,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{1}) + bytes(std::int8_t{-1}) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x8875u)));
    const auto definition = [&](unsigned actorValue) {
        return record(ESM4::REC_MGEF, 0x187a,
            sub(ESM::fourCC("EDID"), std::string("FOSP\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(0x01001c72u) + bytes(.15f) + bytes(actorValue) + bytes(5u)
                + bytes(-1) + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0'))
            + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\restoration.NIF") + '\0'));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {enchantment, scroll, definition(9)});
    const auto* loaded = fixture.mStore.get<ESM4::Book>().search(ESM::FormKey::content("oblivion.esm", 0x8874));
    ASSERT_NE(loaded, nullptr);
    const auto resolved = MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *loaded);
    ASSERT_TRUE(resolved);
    EXPECT_EQ(resolved->mEffectCode, fortify);
    EXPECT_FLOAT_EQ(resolved->mMagnitude, 20.f);
    EXPECT_EQ(resolved->mModel, "MagicEffects\\restoration.NIF");
    fixture.load("patch.esp", {"oblivion.esm"}, {definition(8)});
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(fixture.mStore, *loaded));
}

TEST(OblivionMagicContent, OpenSpellLoadsTheAuthoredTargetProjectile)
{
    constexpr auto open = ESM::fourCC("OPEN");
    const auto makeSpell = [open](std::uint32_t range) {
        return record(ESM4::REC_SPEL, 0x1ceed,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(23u) + bytes(1u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(open))
            + sub(ESM::fourCC("EFIT"), bytes(open) + bytes(20u) + bytes(0u) + bytes(0u) + bytes(range) + bytes(69u)));
    };
    const auto model = "MagicEffects\\alteration.NIF";
    const auto data = bytes(0x38c0u) + bytes(4.3f) + bytes(0u) + bytes(0u) + bytes(-1)
        + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {record(ESM4::REC_MGEF, 0x1886,
        sub(ESM::fourCC("EDID"), bytes(open) + '\0') + sub(ESM::fourCC("DATA"), data)
        + sub(ESM::fourCC("MODL"), std::string(model) + '\0')), makeSpell(2)});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x1ceed);
    const auto* spell = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_TRUE(spell);
    const auto resolved = MWWorld::resolveOblivionOpenSpell(fixture.mStore, *spell);
    ASSERT_TRUE(resolved);
    EXPECT_EQ(resolved->mEffectCode, open);
    EXPECT_FLOAT_EQ(resolved->mMagnitude, 20);
    EXPECT_FLOAT_EQ(resolved->mProjectileSpeedFactor, 1);
    EXPECT_EQ(resolved->mModel, model);
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(1)});
    const auto touch = MWWorld::resolveAltarDelivery(fixture.mStore, key, true);
    ASSERT_TRUE(touch);
    EXPECT_EQ(touch->mRange, ESM4::SpellEffect::Touch);
    EXPECT_FALSE(touch->mScroll);
    EXPECT_FALSE(MWWorld::altarProjectile(fixture.mStore, key));
    auto effect = touch->mEffects.front();
    effect.mMagnitude = 0;
    EXPECT_FALSE(MWWorld::SpellRules::supportsOpenDelivery(fixture.mStore, effect));
    effect.mMagnitude = 12;
    effect.mDuration = 2;
    EXPECT_FALSE(MWWorld::SpellRules::supportsOpenDelivery(fixture.mStore, effect));
    auto power = *fixture.mStore.get<ESM4::Spell>().search(key);
    power.mData->mType = ESM4::SpellData::Power;
    power.mEffects.front().mRange = ESM4::SpellEffect::Target;
    power.mEffects.front().mArea = 15;
    EXPECT_FALSE(MWWorld::supportsPlayerPowerCast(fixture.mStore, power));
    power.mData->mCost = 0;
    EXPECT_TRUE(MWWorld::supportsPlayerPowerCast(fixture.mStore, power));
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, power, {}, 50).mCost, 0.f);
    power.mEffects.front().mRange = ESM4::SpellEffect::Self;
    EXPECT_FALSE(MWWorld::supportsPlayerPowerCast(fixture.mStore, power));
    fixture.load("final.esp", {"oblivion.esm"}, {makeSpell(0)});
    EXPECT_FALSE(MWWorld::resolveAltarDelivery(fixture.mStore, key, true));
    EXPECT_FALSE(MWWorld::resolveOblivionOpenSpell(fixture.mStore,
        *fixture.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionMagicContent, OpenScrollUsesTheEnchantmentForRangeAndLockStrength)
{
    Fixture fixture;
    constexpr auto code = ESM::fourCC("OPEN");
    const auto definition = record(ESM4::REC_MGEF, 0x1886,
        sub(ESM::fourCC("EDID"), bytes(code) + '\0')
        + sub(ESM::fourCC("DATA"), bytes(0x38c0u) + bytes(4.3f) + bytes(0u) + bytes(0u) + bytes(-1)
            + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0'))
        + sub(ESM::fourCC("MODL"), std::string("MagicEffects\\alteration.NIF") + '\0'));
    const auto enchantment = [=](unsigned range, unsigned area, unsigned time) {
        return record(ESM4::REC_ENCH, 0x5d242,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(0u) + bytes(0u) + bytes(0u))
            + sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(80u) + bytes(area) + bytes(time) + bytes(range) + bytes(8u)));
    };
    const auto scroll = record(ESM4::REC_BOOK, 0x898fa,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{ 1 }) + bytes(std::int8_t{ -1 }) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x5d242u)));
    fixture.load("oblivion.esm", {}, { scroll, enchantment(2, 0, 0), definition });
    auto& store = fixture.mStore;
    const auto* book = store.search<ESM4::Book>(ESM::FormKey::content("Oblivion.esm", 0x898fa));
    ASSERT_NE(book, nullptr);
    const auto shot = MWWorld::resolveOblivionScrollProjectile(store, *book);
    ASSERT_TRUE(shot);
    EXPECT_EQ(shot->mEffectCode, code);
    EXPECT_FLOAT_EQ(shot->mMagnitude, 80.f);
    fixture.load("patch.esp", { "oblivion.esm" }, { enchantment(1, 1, 0) });
    EXPECT_FALSE(MWWorld::resolveOblivionScrollProjectile(store, *book));
    const auto cast = MWMechanics::resolvePlayerScrollCast(store, *book);
    ASSERT_TRUE(cast);
    EXPECT_TRUE(cast->mTouch);
    EXPECT_FALSE(cast->mAimed);
    EXPECT_EQ(cast->mCost, 0);
    fixture.load("final.esp", { "oblivion.esm" }, { enchantment(1, 1, 10) });
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
}

TEST(OblivionMagicContent, WeakFireballLoadsTheAuthoredTimedAreaProjectile)
{
    constexpr auto fire = ESM::fourCC("FIDG");
    const auto makeSpell = [fire](std::uint32_t id, std::uint32_t range) {
        return record(ESM4::REC_SPEL, id,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(12u) + bytes(0u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(fire))
            + sub(ESM::fourCC("EFIT"), bytes(fire) + bytes(5u) + bytes(5u) + bytes(3u) + bytes(range) + bytes(8u)));
    };
    const auto model = "MagicEffects\\Fireball.NIF";
    const auto data = bytes(0x21001c75u) + bytes(7.5f) + bytes(8u) + bytes(2u) + bytes(61)
        + bytes(3u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {record(ESM4::REC_MGEF, 0x1872,
        sub(ESM::fourCC("EDID"), bytes(fire) + '\0') + sub(ESM::fourCC("DATA"), data)
        + sub(ESM::fourCC("MODL"), std::string(model) + '\0')), makeSpell(0x1ef7f, 2), makeSpell(0x1ef80, 2)});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x1ef7f);
    const auto* spell = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_TRUE(spell);
    const auto resolved = MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore, *spell);
    ASSERT_TRUE(resolved);
    EXPECT_EQ(resolved->mEffectCode, fire);
    EXPECT_FLOAT_EQ(resolved->mMagnitude, 5);
    EXPECT_EQ(spell->mEffects.front().mArea, 5);
    EXPECT_EQ(spell->mEffects.front().mDuration, 3);
    EXPECT_EQ(resolved->mModel, model);
    EXPECT_TRUE(MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore,
        *fixture.mStore.get<ESM4::Spell>().search(ESM::FormKey::content("oblivion.esm", 0x1ef80))));
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(0x1ef7f, 1)});
    EXPECT_FALSE(MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore,
        *fixture.mStore.get<ESM4::Spell>().search(key)));
}

TEST(OblivionMagicContent, MannimarcoProjectilesRequireTheirAuthoredScriptLinks)
{
    constexpr auto scripted = ESM::fourCC("SEFF");
    constexpr auto paralyze = ESM::fourCC("PARA");
    const auto makeSpell = [&](std::uint32_t form, std::uint32_t script) {
        return record(ESM4::REC_SPEL, form,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(0u) + bytes(0u) + bytes(0x3au))
            + sub(ESM::fourCC("EFID"), bytes(scripted))
            + sub(ESM::fourCC("EFIT"), bytes(scripted) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(2u) + bytes(8u))
            + sub(ESM::fourCC("SCIT"), bytes(script) + bytes(3u) + bytes(paralyze) + bytes(1u)));
    };
    const auto model = "MagicEffects\\illusion.NIF";
    const auto data = bytes(0x41u) + bytes(7.5f) + bytes(8u) + bytes(3u) + bytes(64)
        + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {
        record(ESM4::REC_MGEF, 0x1887, sub(ESM::fourCC("EDID"), bytes(paralyze) + '\0')
            + sub(ESM::fourCC("DATA"), data) + sub(ESM::fourCC("MODL"), std::string(model) + '\0')),
        makeSpell(0x70483, 0x70484), makeSpell(0x70488, 0x70489), makeSpell(0x7048a, 0x70489)});
    const auto projectile = [&](std::uint32_t form) {
        const auto key = ESM::FormKey::content("oblivion.esm", form);
        return MWWorld::resolveOblivionScriptedUtilitySpell(fixture.mStore,
            *fixture.mStore.get<ESM4::Spell>().search(key));
    };
    for (const auto form : {0x70483u, 0x70488u})
    {
        const auto resolved = projectile(form);
        ASSERT_TRUE(resolved);
        EXPECT_EQ(resolved->mEffectCode, scripted);
        EXPECT_FLOAT_EQ(resolved->mMagnitude, 0);
        EXPECT_EQ(resolved->mModel, model);
    }
    EXPECT_TRUE(projectile(0x7048a));
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(0x70483, 0x70489)});
    EXPECT_TRUE(projectile(0x70483));
}

TEST(OblivionMagicContent, WizardsFuryRequiresAllThreeAuthoredTargetEffects)
{
    const auto define = [](std::uint32_t form, std::uint32_t effect, int resistance, float speed, const char* model) {
        const auto data = bytes(0x41u) + bytes(7.5f) + bytes(8u) + bytes(2u) + bytes(resistance)
            + bytes(0u) + bytes(0u) + bytes(speed) + std::string(32, '\0');
        return record(ESM4::REC_MGEF, form, sub(ESM::fourCC("EDID"), bytes(effect) + '\0')
            + sub(ESM::fourCC("DATA"), data) + sub(ESM::fourCC("MODL"), std::string(model) + '\0'));
    };
    const auto effect = [](std::uint32_t code, std::uint32_t magnitude, std::uint32_t duration, std::uint32_t range) {
        return sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(magnitude) + bytes(0u)
                + bytes(duration) + bytes(range) + bytes(8u));
    };
    const auto makeSpell = [&](std::uint32_t form, std::uint32_t magnitude, std::uint32_t duration, std::uint32_t range) {
        return record(ESM4::REC_SPEL, form, sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(14u) + bytes(0u) + bytes(1u))
            + effect(ESM::fourCC("FIDG"), 1, duration, 2)
            + effect(ESM::fourCC("FRDG"), magnitude, 0, range)
            + effect(ESM::fourCC("SHDG"), magnitude, 0, 2));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {
        define(0x1872, ESM::fourCC("FIDG"), 61, 1.f, "MagicEffects\\Fireball.NIF"),
        define(0x187b, ESM::fourCC("FRDG"), 62, 1.f, "MagicEffects\\frostCloud.NIF"),
        define(0x189b, ESM::fourCC("SHDG"), 68, 2.f, "MagicEffects\\shockbolt.NIF"),
        makeSpell(0xc4818, 7, 5, 2), makeSpell(0xc481e, 30, 15, 2), makeSpell(0xc481f, 7, 5, 2)});
    const auto projectile = [&](std::uint32_t form) {
        const auto& spell = *fixture.mStore.get<ESM4::Spell>().search(ESM::FormKey::content("oblivion.esm", form));
        return MWWorld::resolveOblivionTargetSpellDamage(fixture.mStore, spell);
    };
    for (const auto form : {0xc4818u, 0xc481eu})
    {
        const auto resolved = projectile(form);
        ASSERT_TRUE(resolved);
        EXPECT_EQ(resolved->mEffectCode, ESM::fourCC("SHDG"));
        EXPECT_FLOAT_EQ(resolved->mMagnitude, form == 0xc4818 ? 7.f : 30.f);
        EXPECT_FLOAT_EQ(resolved->mProjectileSpeedFactor, 2.f);
    }
    EXPECT_TRUE(projectile(0xc481f));
    fixture.load("patch.esp", {"oblivion.esm"}, {makeSpell(0xc4818, 7, 5, 1), makeSpell(0xc481e, 30, 0, 2)});
    EXPECT_FALSE(projectile(0xc4818));
    EXPECT_FALSE(projectile(0xc481e));
}

TEST(OblivionMagicContent, BuoyancyLoadsBothEffectsAndOneManualMagickaCost)
{
    constexpr auto breath = ESM::fourCC("WABR");
    constexpr auto feather = ESM::fourCC("FTHR");
    const auto definition = [](std::uint32_t id, std::uint32_t code, std::uint32_t flags, float cost,
                                std::uint32_t av, std::uint32_t school, int resistance) {
        const auto data = bytes(flags) + bytes(cost) + bytes(av) + bytes(school) + bytes(resistance)
            + bytes(0u) + bytes(0u) + bytes(1.f) + std::string(32, '\0');
        return record(ESM4::REC_MGEF, id,
            sub(ESM::fourCC("EDID"), bytes(code) + '\0') + sub(ESM::fourCC("DATA"), data));
    };
    const auto effect = [](std::uint32_t code, std::uint32_t magnitude, std::uint32_t av) {
        return sub(ESM::fourCC("EFID"), bytes(code)) + sub(ESM::fourCC("EFIT"),
            bytes(code) + bytes(magnitude) + bytes(0u) + bytes(30u) + bytes(0u) + bytes(av));
    };
    const auto spell = [=](bool includeFeather) {
        return record(ESM4::REC_SPEL, 0x1fbb4,
            sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(34u) + bytes(1u) + bytes(1u))
            + effect(breath, 0, 55) + (includeFeather ? effect(feather, 5, 11) : ""));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {spell(true), definition(0x18a4, breath, 0x01001972, 14.5f, 55, 0, -1),
        definition(0x187d, feather, 0x01001876, .01f, 11, 0, 64)});
    const auto key = ESM::FormKey::content("Oblivion.esm", 0x1fbb4);
    const auto* complete = fixture.mStore.get<ESM4::Spell>().search(key);
    ASSERT_TRUE(complete);
    const auto profile = MWWorld::resolveOblivionBuoyancy(fixture.mStore, *complete);
    ASSERT_TRUE(profile);
    EXPECT_EQ(profile->mFeather, 5.f);
    EXPECT_EQ(profile->mDuration, 30.f);
    const auto cost = MWWorld::describeOblivionSpell(fixture.mStore, *complete, {30, 5, 5, 5, 5, 5}, 50).mCost;
    ASSERT_TRUE(cost);
    EXPECT_GT(*cost, 0.f);

    fixture.load("patch.esp", {"oblivion.esm"}, {spell(false)});
    const auto& single = *fixture.mStore.get<ESM4::Spell>().search(key);
    EXPECT_FALSE(MWWorld::resolveOblivionBuoyancy(fixture.mStore, single));
    EXPECT_EQ(MWWorld::describeOblivionSpell(fixture.mStore, single, {30, 5, 5, 5, 5, 5}, 50).mCost, cost);
}

TEST(OblivionMagicContent, CharmBelongsOnlyToRecipientAndCasterAndRejectsPartialOrExpiredOwnership)
{
    ESM4::RuntimeReferenceState reference;
    reference.mKey = ESM::FormKey::content("oblivion.esm", 0x4bb63);
    reference.mCustomState["unrelated"] = std::int64_t(7);
    const MWWorld::OblivionCharm effect{ESM::FormKey::content("oblivion.esm", 0x47add),
        ESM::FormKey::dynamic("player", 1), 30, 10};
    MWWorld::writeOblivionCharm(reference, effect);
    EXPECT_EQ(MWWorld::readOblivionCharms(reference), std::vector{effect});
    EXPECT_EQ(MWWorld::oblivionCharmModifier(&reference, effect.mCaster), 30);
    EXPECT_EQ(MWWorld::oblivionCharmModifier(&reference, reference.mKey), 0);
    EXPECT_EQ(MWWorld::oblivionCharmModifier(nullptr, effect.mCaster), 0);
    for (const auto* suffix : {".elapsed", ".magnitude"})
    {
        auto partial = reference;
        partial.mCustomState.erase("native.charm." + effect.mSource.serialize() + suffix);
        EXPECT_THROW(MWWorld::readOblivionCharms(partial), std::invalid_argument);
    }
    auto unknown = reference;
    unknown.mCustomState["native.charm.unknown"] = 0.;
    EXPECT_THROW(MWWorld::readOblivionCharms(unknown), std::invalid_argument);
    for (float elapsed : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        auto invalid = effect;
        invalid.mElapsed = elapsed;
        const auto before = reference;
        EXPECT_THROW(MWWorld::writeOblivionCharm(reference, invalid), std::invalid_argument);
        EXPECT_EQ(reference, before);
    }
    MWWorld::writeOblivionCharm(reference, std::nullopt);
    EXPECT_TRUE(MWWorld::readOblivionCharms(reference).empty());
    EXPECT_EQ(reference.mCustomState.size(), 1u);
}

TEST(OblivionMagicContent, EffectIndexTracksMembershipAcrossCastsExpiryGrowthAndSnapshotReplacement)
{
    ESM4::RuntimeState state;
    state.mReferences.resize(2);
    const auto first = ESM::FormKey::content("oblivion.esm", 1);
    const auto second = ESM::FormKey::content("oblivion.esm", 2);
    state.mReferences[0].mKey = first;
    state.mReferences[1].mKey = second;
    MWWorld::OblivionReferenceEffectIndex index;
    EXPECT_TRUE(index.fire(state).empty());
    EXPECT_TRUE(index.charm(state).empty());

    MWWorld::OblivionEnvironmentalFire fire{ESM::FormKey::content("oblivion.esm", 0xabc), 5, 10, 0};
    MWWorld::OblivionCharm charm{ESM::FormKey::content("oblivion.esm", 0x47add),
        ESM::FormKey::dynamic("player", 1), 30, 0};
    MWWorld::writeOblivionEnvironmentalFire(state.mReferences[0], fire);
    MWWorld::writeOblivionCharm(state.mReferences[1], charm);
    index.invalidate(); // Casts may add membership without changing vector storage.
    EXPECT_EQ(index.fire(state), std::vector<ESM::FormKey>{first});
    EXPECT_EQ(index.charm(state), std::vector<ESM::FormKey>{second});

    fire.mElapsed = 3;
    MWWorld::writeOblivionEnvironmentalFire(state.mReferences[0], fire);
    EXPECT_EQ(index.fire(state), std::vector<ESM::FormKey>{first});
    EXPECT_EQ(MWWorld::readOblivionEnvironmentalFire(state.mReferences[0]), fire);
    MWWorld::writeOblivionEnvironmentalFire(state.mReferences[0], std::nullopt);
    index.forgetFire(first);
    MWWorld::writeOblivionCharm(state.mReferences[1], std::nullopt);
    index.forgetCharm(second);
    EXPECT_TRUE(index.fire(state).empty());
    EXPECT_TRUE(index.charm(state).empty());

    auto reference = state.mReferences[0];
    reference.mKey = ESM::FormKey::content("oblivion.esm", 3);
    MWWorld::writeOblivionEnvironmentalFire(reference, fire);
    MWWorld::writeOblivionCharm(reference, charm);
    state.mReferences.push_back(reference);
    EXPECT_EQ(index.fire(state), std::vector<ESM::FormKey>{reference.mKey});
    EXPECT_EQ(index.charm(state), std::vector<ESM::FormKey>{reference.mKey});

    auto replacement = state;
    MWWorld::writeOblivionEnvironmentalFire(replacement.mReferences[2], std::nullopt);
    MWWorld::writeOblivionCharm(replacement.mReferences[2], std::nullopt);
    EXPECT_TRUE(index.fire(replacement).empty());
    EXPECT_TRUE(index.charm(replacement).empty());
    EXPECT_EQ(index.fire(state), std::vector<ESM::FormKey>{reference.mKey});

    // A failed rebuild must not publish a partial membership set.
    state.mReferences[0].mCustomState["native.charm.elapsed"] = 1.;
    index.invalidate();
    EXPECT_THROW(index.fire(state), std::invalid_argument);
    EXPECT_THROW(index.charm(state), std::invalid_argument);
    state.mReferences[0].mCustomState.clear();
    EXPECT_EQ(index.charm(state), std::vector<ESM::FormKey>{reference.mKey});

    // Replacing the vector in the same snapshot is also an epoch change.
    state.mReferences = replacement.mReferences;
    index.invalidate();
    EXPECT_TRUE(index.fire(state).empty());
    EXPECT_TRUE(index.charm(state).empty());
}

TEST(OblivionMagicContent, NirnrootHealthDrainRechecksWinningIngredientAndEffect)
{
    Fixture fixture;
    const auto definition = [](std::uint32_t flags) {
        return record(ESM4::REC_MGEF, 0x186d,
            sub(ESM::fourCC("EDID"), std::string("DRHE\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(.9f) + bytes(8u) + bytes(2u) + bytes(64)
                + std::string(44, '\0')));
    };
    fixture.load("oblivion.esm", {}, {definition(0x01001c77), record(ESM4::REC_INGR, 0x4e940,
        sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(3u))
        + sub(ESM::fourCC("SCRI"), bytes(0xeed76u))
        + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("DRHE")))
        + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("DRHE")) + bytes(20u)
            + bytes(0u) + bytes(120u) + bytes(0u) + bytes(8u)))});
    ESM4::RuntimeState state;
    ESM4::RuntimeActorValues actor;
    actor.mIngredientRestoration = {{ESM::FormKey::content("oblivion.esm", 0x4e940), .25f, -5.f, 1.f, 8}};
    state.mNativeActorValues = {actor};
    EXPECT_NO_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state));
    state.mNativeActorValues[0].mIngredientRestoration[0].mActorValue = 10;
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
    state.mNativeActorValues = {actor};
    fixture.load("patch.esp", {"oblivion.esm"}, {definition(0x01001c76)});
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
}

namespace
{
    std::string cairnBoleteIngredient()
    {
        return record(ESM4::REC_INGR, 0x6251e,
            sub(ESM::fourCC("DATA"), bytes(.1f))
            + sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(1u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("REHE")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("REHE")) + bytes(15u)
                + bytes(0u) + bytes(0u) + bytes(0u) + bytes(8u))
            + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("DGAT")))
            + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("DGAT")) + bytes(30u)
                + bytes(0u) + bytes(0u) + bytes(0u) + bytes(1u)));
    }

    std::string cairnHealthDefinition(float cost = 10.f)
    {
        return record(ESM4::REC_MGEF, 0x188c,
            sub(ESM::fourCC("EDID"), std::string("REHE\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(0x01000870u) + bytes(cost) + bytes(8u)
                + bytes(5u) + bytes(-1) + std::string(44, '\0')));
    }
}

TEST(OblivionMagicContent, MandrakeUsesOnlyFirstSelfCureWithWinningDiseaseDefinition)
{
    const auto cure = ESM::fourCC("CUDI");
    const auto root = record(ESM4::REC_INGR, 0x33683,
        sub(ESM::fourCC("DATA"), bytes(.1f))
        + sub(ESM::fourCC("ENIT"), bytes(1u) + bytes(1u))
        + sub(ESM::fourCC("EFID"), bytes(cure))
        + sub(ESM::fourCC("EFIT"), bytes(cure) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(0u) + bytes(8u))
        + sub(ESM::fourCC("EFID"), bytes(ESM::fourCC("FOAT")))
        + sub(ESM::fourCC("EFIT"), bytes(ESM::fourCC("FOAT")) + bytes(1u) + bytes(0u)
            + bytes(10u) + bytes(0u) + bytes(0u)));
    const auto definition = [](unsigned flags) {
        return record(ESM4::REC_MGEF, 0x1860,
            sub(ESM::fourCC("EDID"), std::string("CUDI\0", 5))
            + sub(ESM::fourCC("DATA"), bytes(flags) + bytes(1400.f) + bytes(0u)
                + bytes(5u) + bytes(-1) + std::string(44, '\0')));
    };
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {root, definition(0x9f0)});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x33683);
    const auto* ingredient = fixture.mStore.search<ESM4::Ingredient>(key);
    ASSERT_NE(ingredient, nullptr);
    const auto cures = [&](const auto& item) { return MWWorld::SpellRules::ingredientCuresDisease(fixture.mStore, item); };
    EXPECT_TRUE(cures(*ingredient));
    auto changed = *ingredient;
    std::swap(changed.mEffects.front(), changed.mEffects.back());
    EXPECT_FALSE(cures(changed));
    changed = *ingredient;
    changed.mScriptId = ESM::FormId{0x900, 1};
    EXPECT_FALSE(cures(changed));
    changed = *ingredient;
    changed.mEffects.front().mDuration = 1;
    EXPECT_FALSE(cures(changed));
    changed = *ingredient;
    changed.mEffects.front().mRange = 1;
    EXPECT_FALSE(cures(changed));
    const auto previous = *ingredient;
    fixture.load("patch.esp", {"oblivion.esm"}, {definition(0)});
    EXPECT_FALSE(cures(previous));
}

TEST(OblivionMagicContent, OriginalCairnFirstHealthEffectResolvesAndRechecksSavedProfile)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {cairnBoleteIngredient(), cairnHealthDefinition()});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x6251e);
    const auto* ingredient = fixture.mStore.search<ESM4::Ingredient>(key);
    ASSERT_NE(ingredient, nullptr);
    EXPECT_EQ(MWWorld::resolveOblivionIngredientHealthRestoration(fixture.mStore, *ingredient),
        ESM4::NoviceIngredientHealthRestoration);
    EXPECT_FALSE(MWWorld::resolveOblivionIngredientFatigue(fixture.mStore, *ingredient));
    for (unsigned change = 0; change < 8; ++change)
    {
        auto bad = *ingredient;
        if (change == 0) bad.mScriptId = ESM::FormId{0x900, 1};
        if (change == 1) bad.mEnchantment.flags = 3;
        if (change == 2) bad.mEffects.front().mMagnitude = 0;
        if (change == 3) bad.mEffects.front().mDuration = 1;
        if (change == 4) bad.mEffects.front().mActorValue = 9;
        if (change == 5) bad.mEffects.front().mArea = 1;
        if (change == 6) bad.mEffects.front().mRange = 1;
        if (change == 7) bad.mEffects.front().mId = ESM::fourCC("DGHE");
        EXPECT_FALSE(MWWorld::resolveOblivionIngredientHealthRestoration(fixture.mStore, bad));
    }
    ESM4::RuntimeState state;
    ESM4::RuntimeActorValues actor;
    actor.mIngredientRestoration = {{key, .5f, 1.f, 3.f, 8}};
    state.mNativeActorValues = {actor};
    EXPECT_NO_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state));
    state.mNativeActorValues[0].mIngredientRestoration[0].mActorValue = 10;
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
    state.mNativeActorValues = {actor};
    fixture.load("patch.esp", {"oblivion.esm"}, {cairnHealthDefinition(11.f)});
    EXPECT_THROW(MWWorld::validateOblivionIngredientRestoration(fixture.mStore, state), std::invalid_argument);
}

TEST(OblivionMagicContent, CairnDeletedWinningIngredientCannotAdmitOrRestoreHealthOwner)
{
    Fixture fixture;
    fixture.load("oblivion.esm", {}, {cairnBoleteIngredient(), cairnHealthDefinition()});
    const auto key = ESM::FormKey::content("oblivion.esm", 0x6251e);
    const auto previous = *fixture.mStore.search<ESM4::Ingredient>(key);
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_INGR, 0x6251e, {}, true)});
    EXPECT_FALSE(MWWorld::resolveOblivionIngredientHealthRestoration(fixture.mStore, previous));
}

TEST(OblivionLevelledActor, PlacedCreatureTemplateAdmitsNestedNpcWithoutChangingDynamicSpawns)
{
    Fixture fixture;
    const auto entry = [](unsigned child) {
        return sub(ESM::fourCC("LVLO"), bytes(1u) + bytes(child) + bytes(1u));
    };
    fixture.load("oblivion.esm", {}, {record(ESM4::REC_CREA, 0x90ab7, {}),
        record(ESM4::REC_NPC_, 0x92da5, {}), record(ESM4::REC_NPC_, 0x92da6, {}),
        record(ESM4::REC_LVLC, 0x88b48, entry(0x92da5)),
        record(ESM4::REC_LVLC, 0x1896b1, entry(0x88b48) + sub(ESM::fourCC("TNAM"), bytes(0x90ab7u)))});
    auto& store = fixture.mStore;
    ESM4::Reference ref{};
    ref.mId = {0x7200e, 1};
    ref.mFormKey = ESM::FormKey::content("oblivion.esm", 0x7200e);
    ref.mBaseObj = {0x1896b1, 1};
    ref.mBaseKey = ESM::FormKey::content("oblivion.esm", 0x1896b1);
    store.getWritable<ESM4::Reference>().insertStatic(ref, ref.mFormKey);
    EXPECT_TRUE(MWWorld::supportsOblivionLevelledPlacement(store, ref.mBaseKey, 1));
    EXPECT_FALSE(MWWorld::supportsOblivionLevelledActor(store, ref.mBaseKey, 1, true, true));

    ESM4::RuntimeReferenceState saved;
    saved.mKey = ref.mFormKey;
    saved.mBase = ESM::FormKey::content("oblivion.esm", 0x92da5);
    saved.mCustomState["native.levelled_actor.level"] = std::int64_t(1);
    saved.mCustomState["native.levelled_actor.empty"] = false;
    EXPECT_FALSE(MWWorld::oblivionLevelledActorListContains(store, ref.mBaseKey, saved.mBase, 1));
    EXPECT_TRUE(MWWorld::validateOblivionLevelledActor(store, saved));
    auto unrelated = saved;
    unrelated.mBase = ESM::FormKey::content("oblivion.esm", 0x92da6);
    EXPECT_THROW(MWWorld::validateOblivionLevelledActor(store, unrelated), std::invalid_argument);

    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_CREA, 0x90ab7, {}, true)});
    EXPECT_FALSE(MWWorld::supportsOblivionLevelledPlacement(store, ref.mBaseKey, 1));
    EXPECT_THROW(MWWorld::validateOblivionLevelledActor(store, saved), std::invalid_argument);
}

TEST(OblivionLevelledActor, NestedAttackListCanRepeatButNotReplaceTheSpawnTemplate)
{
    Fixture fixture;
    const auto list = [](unsigned id, unsigned actorTemplate, unsigned child) {
        return record(ESM4::REC_LVLC, id,
            sub(ESM::fourCC("LVLO"), bytes(1u) + bytes(child) + bytes(1u))
            + sub(ESM::fourCC("TNAM"), bytes(actorTemplate)));
    };
    fixture.load("oblivion.esm", {}, {record(ESM4::REC_CREA, 0x4682e, {}), record(ESM4::REC_CREA, 0x12002, {}),
        list(0x895ff, 0x4682e, 0x46828), list(0x46828, 0x4682e, 0x12002)});
    const auto root = ESM::FormKey::content("oblivion.esm", 0x895ff);
    EXPECT_FALSE(MWWorld::supportsOblivionLevelledActor(fixture.mStore, root, 1));
    EXPECT_TRUE(MWWorld::supportsOblivionLevelledActor(fixture.mStore, root, 1, true));
    fixture.load("patch.esp", {"oblivion.esm"}, {list(0x46828, 0x12002, 0x12002)});
    EXPECT_FALSE(MWWorld::supportsOblivionLevelledActor(fixture.mStore, root, 1, true));
}

TEST(OblivionCombatMagicStore, SummonSpellsAndScrollsRequireTheirOwnWinningActorAndSelfTimer)
{
    Fixture fixture;
    const auto code = ESM::fourCC("ZSKE");
    const auto source = ESM::FormKey::content("Oblivion.esm", 0x15acf);
    const auto learned = ESM::FormKey::content("Oblivion.esm", 0xaa05f);
    const auto effect = [=](unsigned range, unsigned time) {
        return sub(ESM::fourCC("EFID"), bytes(code))
            + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(0u) + bytes(0u) + bytes(time) + bytes(range) + bytes(8u));
    };
    const auto scroll = record(ESM4::REC_BOOK, 0x15acf,
        sub(ESM::fourCC("DATA"), bytes(std::uint8_t{ 1 }) + bytes(std::int8_t{ -1 }) + bytes(0u) + bytes(.1f))
        + sub(ESM::fourCC("ENAM"), bytes(0x1001u)));
    const auto enchantment = [&](unsigned range, unsigned time) {
        return record(ESM4::REC_ENCH, 0x1001,
            sub(ESM::fourCC("ENIT"), bytes(0u) + bytes(0u) + bytes(0u) + bytes(0u)) + effect(range, time));
    };
    const auto spell = record(ESM4::REC_SPEL, 0xaa05f,
        sub(ESM::fourCC("SPIT"), bytes(0u) + bytes(45u) + bytes(1u) + bytes(4u)) + effect(0, 40));
    const auto definition = record(ESM4::REC_MGEF, 0x1002,
        sub(ESM::fourCC("EDID"), bytes(code) + '\0')
        + sub(ESM::fourCC("DATA"), bytes(0x42912u) + bytes(1.f) + bytes(0xc8bcfu) + bytes(1u) + bytes(-1)
            + std::string(44, '\0')));
    fixture.load("oblivion.esm", {}, { scroll, enchantment(0, 25), spell, record(ESM4::REC_CREA, 0xc8bcf, {}) });
    auto& store = fixture.mStore;
    const auto* book = store.search<ESM4::Book>(source);
    ASSERT_NE(book, nullptr);
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
    EXPECT_FALSE(MWWorld::SpellRules::resolvePlayerSummon(store, learned));
    fixture.load("patch.esp", { "oblivion.esm" }, { definition });
    const auto* setting = MWWorld::SpellRules::ingredientEffectDefinition(store, code);
    ASSERT_TRUE(setting && setting->mData && setting->mData->mAssociatedForm);
    EXPECT_EQ(*setting->mData->mAssociatedForm, ESM::FormKey::content("Oblivion.esm", 0xc8bcf));
    ASSERT_TRUE(store.search<ESM4::Creature>(*setting->mData->mAssociatedForm));
    ASSERT_TRUE(MWWorld::SpellRules::resolveSingleScrollEnchantment(store, *book));
    ASSERT_TRUE(MWWorld::SpellRules::resolvePlayerSummon(store, source));
    const auto cast = MWMechanics::resolvePlayerScrollCast(store, *book);
    ASSERT_TRUE(cast);
    EXPECT_FALSE(cast->mTouch || cast->mAimed);
    EXPECT_EQ(cast->mCost, 0);
    const auto summon = MWWorld::SpellRules::resolvePlayerSummon(store, source);
    const auto ordinary = MWWorld::SpellRules::resolvePlayerSummon(store, learned);
    ASSERT_TRUE(summon && ordinary);
    EXPECT_EQ(summon->mDuration, 25);
    EXPECT_EQ(ordinary->mDuration, 40);
    EXPECT_EQ(summon->mDefinition.mData->mAssociatedForm, ESM::FormKey::content("Oblivion.esm", 0xc8bcf));
    fixture.load("other.esm", { "oblivion.esm" }, { enchantment(1, 25) });
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
    fixture.load("final.esp", { "oblivion.esm" }, { enchantment(0, 0), record(ESM4::REC_CREA, 0xc8bcf, {}, true) });
    EXPECT_FALSE(MWMechanics::resolvePlayerScrollCast(store, *book));
    EXPECT_FALSE(MWWorld::SpellRules::resolvePlayerSummon(store, learned));
}

TEST(OblivionCombatMagicStore, FleshAtronachGreaterPowerRequiresItsWinningLeveledCreatureList)
{
    Fixture fixture;
    const auto code = ESM::fourCC("Z004");
    const auto spell = record(ESM4::REC_SPEL, 0x14b35,
        sub(ESM::fourCC("SPIT"), bytes(2u) + bytes(0u) + bytes(3u) + std::string("\1\0\0\0", 4))
        + sub(ESM::fourCC("EFID"), bytes(code))
        + sub(ESM::fourCC("EFIT"), bytes(code) + bytes(0u) + bytes(0u) + bytes(120u) + bytes(0u) + bytes(69u)));
    const auto effect = record(ESM4::REC_MGEF, 0x3a86e,
        sub(ESM::fourCC("EDID"), std::string("Z004\0", 5))
        + sub(ESM::fourCC("DATA"), bytes(0x42112u) + bytes(1.f) + bytes(0x459aau) + bytes(1u) + bytes(-1)
            + std::string(44, '\0')));
    const auto list = record(ESM4::REC_LVLC, 0x459aa, sub(ESM::fourCC("LVLO"),
        bytes(1u) + bytes(0x7e0b1u) + bytes(1u)));
    fixture.load("oblivion.esm", {}, {spell, effect, list});

    const auto* power = fixture.mStore.search<ESM4::Spell>(ESM::FormKey::content("oblivion.esm", 0x14b35));
    ASSERT_NE(power, nullptr);
    const auto* definition = MWWorld::resolveOblivionAccessionSummon(fixture.mStore, *power);
    ASSERT_NE(definition, nullptr);
    EXPECT_EQ(definition->mData->mAssociatedForm, ESM::FormKey::content("oblivion.esm", 0x459aa));

    auto shorter = *power;
    shorter.mEffects.front().mDuration = 60;
    EXPECT_TRUE(MWWorld::resolveOblivionAccessionSummon(fixture.mStore, shorter));
    fixture.load("patch.esp", {"oblivion.esm"}, {record(ESM4::REC_LVLC, 0x459aa, {}, true)});
    EXPECT_FALSE(MWWorld::resolveOblivionAccessionSummon(fixture.mStore, *power));
}

TEST(OblivionCombatMagicStore, SummonIndexRequiresPositiveFiniteTimeAndDefersAuthoredDurationToStore)
{
    ESM4::RuntimeState state;
    const auto actor = ESM::FormKey::dynamic("native-reference", 1);
    auto& reference = state.mReferences.emplace_back();
    reference.mKey = actor;
    reference.mCustomState["native.summon.spell"] = ESM::FormKey::content("oblivion.esm", 0x14b35).serialize();
    reference.mCustomState["native.summon.remaining"] = 120.0;
    MWWorld::OblivionReferenceEffectIndex index;
    EXPECT_EQ(index.summons(state), (std::vector{actor}));

    index.invalidate();
    reference.mCustomState["native.summon.remaining"] = 0.0;
    EXPECT_THROW(index.summons(state), std::invalid_argument);
    reference.mCustomState["native.summon.remaining"] = std::numeric_limits<double>::infinity();
    reference.mCustomState["native.summon.spell"] = ESM::FormKey::content("oblivion.esm", 0x3161e).serialize();
    EXPECT_THROW(index.summons(state), std::invalid_argument);
    reference.mCustomState["native.summon.remaining"] = 60.0;
    EXPECT_EQ(index.summons(state), (std::vector{actor}));
}

TEST(OblivionCombatMagicStore, ScriptGrantedAbilitiesFollowTheWinningEffects)
{
    ESM4::Spell ability{};
    ability.mFormKey = ESM::FormKey::content("other.esp", 0x930);
    ability.mData.emplace().mType = 4;
    ability.mEffects = {{ESM::fourCC("FOSK"), 12, 0, 0, 0, 32, {}},
        {ESM::fourCC("FOAT"), 20, 0, 0, 0, 7, {}}};
    EXPECT_TRUE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mEffects.back().mActorValue = 8;
    EXPECT_FALSE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mEffects.pop_back();
    EXPECT_TRUE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mEffects.front().mActorValue = 11;
    EXPECT_FALSE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));

    ability.mEffects = {{ESM::fourCC("WKFI"), 17, 0, 0, 0, 61, {}}};
    EXPECT_TRUE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mEffects.front().mRange = 1;
    EXPECT_FALSE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mFormKey = ESM::FormKey::content("Knights.esp", 0xe07);
    ability.mEffects.front().mRange = 0;
    ability.mEffects.front().mScriptEffect.emplace();
    EXPECT_FALSE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));

    ability.mEffects = {{ESM::fourCC("DGFA"), 3, 0, 0, 0, 10, {}}};
    EXPECT_TRUE(MWWorld::isOblivionFatigueDamageAbility(ability));
    EXPECT_FALSE(MWWorld::isOblivionNonPlayerPassiveAbility(ability));
    ability.mEffects.front().mDuration = 2;
    EXPECT_FALSE(MWWorld::isOblivionFatigueDamageAbility(ability));
    ability.mEffects.front().mDuration = 0;
    ability.mData->mType = 0;
    EXPECT_FALSE(MWWorld::isOblivionFatigueDamageAbility(ability));
}

TEST(OblivionCombatMagicStore, LesserPowerRestoresHealthOnlyOnImmediateTouch)
{
    ESM4::Spell power{};
    power.mFormKey = ESM::FormKey::content("other.esp", 0x812);
    power.mData.emplace().mType = 3;
    power.mEffects = {{ESM::fourCC("REHE"), 23, 0, 0, 1, 8, {}}};
    EXPECT_EQ(MWWorld::resolveOblivionTouchRestoration(power), &power.mEffects.front());
    power.mEffects.front().mRange = 0;
    EXPECT_EQ(MWWorld::resolveOblivionTouchRestoration(power), nullptr);
    power.mEffects.front().mRange = 1;
    power.mEffects.front().mScriptEffect.emplace();
    EXPECT_EQ(MWWorld::resolveOblivionTouchRestoration(power), nullptr);
    power.mEffects.front().mScriptEffect.reset();
    power.mFlags |= ESM4::Rec_Deleted;
    EXPECT_EQ(MWWorld::resolveOblivionTouchRestoration(power), nullptr);
}

TEST(OblivionCombatMagicStore, MeleeAndProjectilesShareOnlyElementalResistances)
{
    using namespace MWWorld::SpellRules;
    for (const auto& [code, expected] : { std::pair{ ESM::fourCC("FIDG"), 61 },
             std::pair{ ESM::fourCC("FRDG"), 62 }, std::pair{ ESM::fourCC("SHDG"), 68 } })
    {
        EXPECT_EQ(elementalResistance(code), expected);
        EXPECT_EQ(projectileDamageResistance(code), expected);
    }
    EXPECT_FALSE(elementalResistance(ESM::fourCC("DGHE")));
    EXPECT_EQ(projectileDamageResistance(ESM::fourCC("DGHE")), 64);
    EXPECT_FALSE(elementalResistance(ESM::fourCC("WKSH")));
    EXPECT_EQ(projectileDamageResistance(ESM::fourCC("WKSH")), -1);
}

TEST(OblivionCombatMagicStore, TimedModifierValidatesTargetAndSignTogether)
{
    using Modifier = ESM4::RuntimeMeleeEnchantmentModifier;
    Modifier effect{ ESM::FormKey::content("oblivion.esm", 0x90c46), ESM::FormKey::dynamic("player", 1), 8, -1, 1 };
    for (unsigned id = 0; id <= 255; ++id)
    {
        effect.mActorValue = id;
        for (float delta : { -1.f, 0.f, 1.f, 2.f })
        {
            effect.mDelta = delta;
            const bool valid = ((id == 8 || id == 64 || id == 68) && delta < 0)
                || ((id == 26 || id == 32) && delta != 0) || ((id == 49 || id == 255) && delta == 1);
            if (valid)
            {
                EXPECT_NO_THROW(effect.validate()) << id << " " << delta;
            }
            else
            {
                EXPECT_THROW(effect.validate(), std::runtime_error) << id << " " << delta;
            }
        }
    }
}

TEST(OblivionProjectileLayout, ReadsCompleteSpeedOnlyOnceAndRequiresOneTerminatedModel)
{
    ESM4::EffectSetting definition;
    ESM4::SpellEffect effect{};
    effect.mMagnitude = 9;
    auto resolve = [&] { return MWWorld::SpellRules::resolveUtilityProjectile(definition, effect, 68); };
    auto& fields = definition.mSubRecords;
    fields.push_back({ ESM::fourCC("MODL"), false, { 'x', 0 } });
    EXPECT_FALSE(resolve());
    fields.push_back({ ESM::fourCC("DATA"), false, std::vector<std::uint8_t>(32) });
    EXPECT_FALSE(resolve());
    fields.back().mData[30] = 0xc0;
    fields.back().mData[31] = 0x3f;
    const auto result = resolve();
    ASSERT_TRUE(result);
    EXPECT_FLOAT_EQ(result->mProjectileSpeedFactor, 1.5f);
    EXPECT_EQ(result->mModel, "x");
    EXPECT_EQ(result->mResistanceActorValue, 68);
    EXPECT_EQ(result->mMagnitude, 9.f);
    fields.push_back(fields.back());
    EXPECT_FALSE(resolve());
    fields.pop_back();
    fields.front().mData.back() = 'y';
    EXPECT_FALSE(resolve());
    fields.front().mData.back() = 0;
    fields.back().mData.pop_back();
    EXPECT_FALSE(resolve());
}
