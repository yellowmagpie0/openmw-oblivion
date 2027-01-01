#include <apps/openmw/mwworld/esmstore.hpp>

#include <components/esm3/loadnpc.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/misc/strings/lower.hpp>

#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>
#include <games/oblivion/mechanics/spellrules.hpp>
#include <games/oblivion/rules/strikeeffects.hpp>
#include <games/oblivion/scripts/visualabilities.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace
{
    // Opt into the same installed Data directory as the archive layout tests.
    std::vector<std::filesystem::path> installedMagicFiles()
    {
        if (const char* data = std::getenv("OBLIVION_UI_DATA"); data && *data)
            return { std::filesystem::path(data) / "Oblivion.esm" };
        return {};
    }

    class InstalledOblivionMagic : public testing::TestWithParam<std::filesystem::path>
    {
    protected:
        MWWorld::ESMStore store;

        void SetUp() override
        {
            auto file = std::make_unique<std::ifstream>(GetParam(), std::ios::binary);
            ASSERT_TRUE(*file);
            ESM4::Reader reader(std::move(file), GetParam().filename(), nullptr, nullptr, true);
            reader.setModIndex(0);
            reader.updateModIndices({ { "oblivion.esm", 0 } });
            store.loadESM4(reader, nullptr);
        }
    };

    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(InstalledOblivionMagic);
    INSTANTIATE_TEST_SUITE_P(Stock, InstalledOblivionMagic, testing::ValuesIn(installedMagicFiles()));

    TEST_P(InstalledOblivionMagic, TrapStonesLaunchAllFiveFrostAndShockRanks)
    {
        // The two installed autofire scripts select different spells at each level band.
        for (const auto id : { 0xa97eau, 0xa97ebu, 0xa97ecu, 0xa97edu, 0xa97eeu,
                 0xa97f3u, 0xa97f4u, 0xa97f8u, 0xa97fdu, 0xa97f9u })
        {
            SCOPED_TRACE(id);
            const auto* spell = store.search<ESM4::Spell>(ESM::FormKey::content("Oblivion.esm", id));
            ASSERT_NE(spell, nullptr);
            ASSERT_EQ(spell->mEffects.size(), 1u);
            const auto bolt = MWWorld::SpellRules::environmentalProjectile(store, *spell);
            ASSERT_TRUE(bolt);
            const bool frost = spell->mEffects.front().mId == ESM::fourCC("FRDG");
            EXPECT_EQ(bolt->mEffectCode, spell->mEffects.front().mId);
            EXPECT_EQ(bolt->mResistanceActorValue, frost ? ESM4::AV::ResistFrost : ESM4::AV::ResistShock);
            EXPECT_EQ(bolt->mMagnitude, spell->mEffects.front().mMagnitude);
            EXPECT_FALSE(bolt->mModel.empty());
        }
    }

    TEST_P(InstalledOblivionMagic, NamiraReflectsOnlyPhysicalMeleeDamage)
    {
        const auto* ring = store.search<ESM4::Enchantment>(ESM::FormKey::content("Oblivion.esm", 0x7C300));
        ASSERT_NE(ring, nullptr);
        std::array<float, ESM4::AV::Count> values{};
        ESM4::addApparelModifiers(values, ring->mEffects);
        const float percent = values[ESM4::AV::ReflectDamage];
        ASSERT_EQ(percent, 12.f);
        EXPECT_FLOAT_EQ(ESM4::reflectedMeleeDamage(12.75f, percent), 1.53f);
        EXPECT_EQ(ESM4::reflectedMeleeDamage(0.f, percent), 0.f);
        EXPECT_EQ(ESM4::reflectedMeleeDamage(12.f, -1.f), 0.f);
        EXPECT_EQ(ESM4::reflectedMeleeDamage(12.f, 110.f), 12.f);
    }

    TEST_P(InstalledOblivionMagic, SanguineRoseHasAnInstantHostileStaffEffect)
    {
        const auto* staff = store.search<ESM4::Weapon>(ESM::FormKey::content("Oblivion.esm", 0x0228EF));
        ASSERT_NE(staff, nullptr);
        const auto* enchantment = store.get<ESM4::Enchantment>().search(staff->mEnchantment);
        ASSERT_NE(enchantment, nullptr);
        EXPECT_EQ(enchantment->mFormKey, ESM::FormKey::content("Oblivion.esm", 0x07BABD));
        ASSERT_TRUE(enchantment->mData);
        EXPECT_EQ(enchantment->mData->mCost, 300u);
        const auto* effect = MWWorld::resolveOblivionInstantScriptedStaff(*enchantment);
        ASSERT_NE(effect, nullptr);
        EXPECT_EQ(effect->mScriptEffect->mScript, ESM::FormKey::content("Oblivion.esm", 0x07BAB8));
        EXPECT_FALSE(MWWorld::resolveOblivionStaffCastInputs(store, *staff));
        auto invalid = *enchantment;
        invalid.mEffects.front().mDuration = 1;
        EXPECT_EQ(MWWorld::resolveOblivionInstantScriptedStaff(invalid), nullptr);
        invalid = *enchantment;
        invalid.mEffects.front().mScriptEffect->mFlags = 0;
        EXPECT_EQ(MWWorld::resolveOblivionInstantScriptedStaff(invalid), nullptr);
    }

    TEST_P(InstalledOblivionMagic, MixedStrikeRefreshesOnlyTheWieldersLight)
    {
        const auto key = ESM::FormKey::content("Oblivion.esm", 0x977BA);
        const auto* enchantment = store.search<ESM4::Enchantment>(key);
        ASSERT_NE(enchantment, nullptr);
        auto effects = enchantment->mEffects;
        ASSERT_EQ(effects.size(), 2);
        ASSERT_EQ(effects[1].mId, ESM::fourCC("FRDG"));
        ASSERT_EQ(ESM4::strikeLight(effects), &effects[0]);
        ESM4::RuntimeActorValues wielder;
        ESM4::refreshStrikeLight(wielder, key, effects[0]);
        EXPECT_EQ(ESM4::advanceTimedMagic(wielder, 3.f, false), 0.f);
        std::ranges::reverse(effects);
        ASSERT_EQ(ESM4::strikeLight(effects), &effects[1]);
        ESM4::refreshStrikeLight(wielder, key, effects[1]);
        ASSERT_EQ(wielder.mTimedMagic.size(), 1);
        const auto& light = wielder.mTimedMagic.front();
        EXPECT_EQ(light.mSource, key);
        EXPECT_EQ(light.mOrigin, ESM4::MagicOrigin::Strike);
        EXPECT_EQ(light.mCode, ESM::fourCC("LGHT"));
        EXPECT_EQ(light.mMagnitude, 100.f);
        EXPECT_EQ(light.mElapsed, 0.f);
        EXPECT_NO_THROW(MWWorld::validatePlayerMagic(store, light, nullptr));
        EXPECT_EQ(ESM4::advanceTimedMagic(wielder, 5.f, false), 0.f);
        EXPECT_TRUE(wielder.mTimedMagic.empty());
        effects[1].mRange = ESM4::SpellEffect::Touch;
        EXPECT_EQ(ESM4::strikeLight(effects), nullptr);
    }

    TEST_P(InstalledOblivionMagic, TimedTargetScriptsUseTheirOwnSchoolAndProjectile)
    {
        for (const auto id : { 0x1CEA4u, 0x1C10Eu })
        {
            const auto key = ESM::FormKey::content("Oblivion.esm", id);
            const auto* spell = store.search<ESM4::Spell>(key);
            ASSERT_NE(spell, nullptr);
            SCOPED_TRACE(spell->mEditorId);
            const auto delivery = MWWorld::resolveAltarDelivery(store, key, true);
            ASSERT_TRUE(delivery);
            ASSERT_EQ(delivery->mEffects.size(), 1);
            const auto& effect = delivery->mEffects.front();
            ASSERT_TRUE(effect.mScriptEffect);
            EXPECT_EQ(effect.mId, ESM::fourCC("SEFF"));
            EXPECT_EQ(effect.mDuration, 120u);
            EXPECT_EQ(effect.mArea, 1u);
            EXPECT_EQ(delivery->mRange, ESM4::SpellEffect::Target);
            const auto projectile = MWWorld::altarProjectile(store, key);
            ASSERT_TRUE(projectile);
            EXPECT_FALSE(projectile->mModel.empty());
            EXPECT_GT(projectile->mProjectileSpeedFactor, 0.f);
            const auto low = MWWorld::describeOblivionSpell(store, *spell, { 5, 5, 5, 5, 5, 5 }, 50);
            const auto high = MWWorld::describeOblivionSpell(store, *spell, { 95, 5, 5, 5, 5, 5 }, 50);
            ASSERT_TRUE(low.mCost);
            ASSERT_TRUE(high.mCost);
            EXPECT_GT(*low.mCost, *high.mCost);
            EXPECT_GT(*high.mCost, 0.f);
        }
    }

    TEST_P(InstalledOblivionMagic, MixedScriptAndDrainPreserveBothTargetEffects)
    {
        const auto key = ESM::FormKey::content("Oblivion.esm", 0x1C12C);
        const auto* spell = store.search<ESM4::Spell>(key);
        ASSERT_NE(spell, nullptr);
        const auto delivery = MWWorld::resolveAltarDelivery(store, key, true);
        ASSERT_TRUE(delivery);
        EXPECT_EQ(delivery->mRange, ESM4::SpellEffect::Target);
        ASSERT_EQ(delivery->mEffects.size(), 2u);
        const auto& script = delivery->mEffects.front();
        ASSERT_TRUE(script.mScriptEffect);
        EXPECT_EQ(script.mDuration, 120u);
        EXPECT_EQ(script.mArea, 300u);
        const auto& drain = delivery->mEffects.back();
        EXPECT_EQ(drain.mId, ESM::fourCC("DRHE"));
        EXPECT_EQ(drain.mMagnitude, 1u);
        EXPECT_EQ(drain.mArea, 50u);
        EXPECT_FALSE(drain.mScriptEffect);
        ASSERT_TRUE(MWWorld::altarProjectile(store, key));
        const auto low = MWWorld::describeOblivionSpell(store, *spell, { 5, 5, 5, 5, 5, 5 }, 50);
        const auto high = MWWorld::describeOblivionSpell(store, *spell, { 95, 5, 5, 5, 5, 5 }, 50);
        ASSERT_TRUE(low.mCost);
        ASSERT_TRUE(high.mCost);
        EXPECT_GT(*low.mCost, *high.mCost);
    }

    TEST_P(InstalledOblivionMagic, AllNamedOrdinarySpellsOfferedByMerchantsHaveDelivery)
    {
        std::set<ESM::FormId> offered;
        for (const auto& npc : store.get<ESM4::Npc>())
            if (!(npc.mFlags & ESM4::Rec_Deleted) && (npc.mAIData.aiFlags & ESM::NPC::Spells))
                offered.insert(npc.mSpell.begin(), npc.mSpell.end());

        int total = 0;
        const auto& spells = store.get<ESM4::Spell>();
        for (const auto& spell : spells)
        {
            if (!offered.contains(spell.mId) || (spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.empty() || spell.mFullName.empty())
                continue;
            SCOPED_TRACE(spell.mEditorId);
            ++total;
            const auto key = spells.findFormKey(ESM::RefId(spell.mId));
            ASSERT_TRUE(key);
            const auto delivery = MWWorld::resolveAltarDelivery(store, *key, true);
            EXPECT_TRUE(delivery);
            if (delivery)
            {
                EXPECT_EQ(delivery->mRange,
                    std::ranges::max_element(spell.mEffects, {}, &ESM4::SpellEffect::mRange)->mRange);
                EXPECT_FALSE(delivery->mDailyPower);
                EXPECT_FALSE(delivery->mScroll);
            }
        }
        RecordProperty("merchant_spells", total);
        EXPECT_EQ(total, 311);
    }

    TEST_P(InstalledOblivionMagic, PlayableRaceBirthsignVampireAndDoomstonePowers)
    {
        std::set<ESM::FormId> granted;
        for (const auto& race : store.get<ESM4::Race>())
            if (!(race.mFlags & ESM4::Rec_Deleted) && (race.mRaceFlags & 1))
                granted.insert(race.mBonusSpells.begin(), race.mBonusSpells.end());
        for (const auto& sign : store.get<ESM4::BirthSign>())
            if (!(sign.mFlags & ESM4::Rec_Deleted))
                granted.insert(sign.mSpells.begin(), sign.mSpells.end());

        const auto& spells = store.get<ESM4::Spell>();
        int grantedPowers = 0;
        int otherPowers = 0;
        for (const auto& spell : spells)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || (spell.mData->mType != ESM4::SpellData::Power && spell.mData->mType != ESM4::SpellData::LesserPower))
                continue;
            if (granted.contains(spell.mId))
                ++grantedPowers;
            else if (spell.mEditorId.starts_with("Vampire") || spell.mEditorId.starts_with("Doomstone"))
                ++otherPowers;
            else
                continue;

            SCOPED_TRACE(spell.mEditorId);
            const auto key = spells.findFormKey(ESM::RefId(spell.mId));
            ASSERT_TRUE(key);
            const auto delivery = MWWorld::resolveAltarDelivery(store, *key, true);
            EXPECT_TRUE(delivery);
            if (!delivery)
                continue;
            EXPECT_EQ(delivery->mRange,
                std::ranges::max_element(spell.mEffects, {}, &ESM4::SpellEffect::mRange)->mRange);
            EXPECT_EQ(delivery->mDailyPower, spell.mData->mType == ESM4::SpellData::Power);
            EXPECT_EQ(delivery->mCost, spell.mData->mCost);
            EXPECT_EQ(MWWorld::describeOblivionSpell(store, spell, {}, 50).mCost, delivery->mCost);
        }
        RecordProperty("race_birthsign_powers", grantedPowers);
        RecordProperty("vampire_doomstone_powers", otherPowers);
        EXPECT_EQ(grantedPowers, 19);
        EXPECT_EQ(otherPowers, 27);
    }

    TEST_P(InstalledOblivionMagic, ScrollReadinessAndDeliveryAgreeAcrossTheMagicMenu)
    {
        // Count the raw BOOK flags independently so an admission failure
        // cannot silently shrink the inventory under test.
        int total = 0;
        std::array<int, 3> available{};
        for (const auto& book : store.get<ESM4::Book>())
        {
            if ((book.mFlags & ESM4::Rec_Deleted) || !(book.mData.flags & ESM4::Book::Flag_Scroll)
                || book.mEnchantment.isZeroOrUnset())
                continue;
            SCOPED_TRACE(book.mFullName);
            ++total;
            const auto* enchantment = MWWorld::resolveOblivionScrollEnchantment(store, book);
            ASSERT_TRUE(enchantment);
            const auto cast = MWMechanics::resolvePlayerScrollCast(store, book);
            EXPECT_TRUE(MWWorld::supportsOblivionScrollCast(store, book));
            EXPECT_TRUE(cast);
            if (!cast)
                continue;
            const auto delivery = std::ranges::max_element(
                enchantment->mEffects, {}, &ESM4::SpellEffect::mRange)->mRange;
            ASSERT_LT(delivery, available.size());
            ++available[delivery];
            EXPECT_EQ(cast->mCost, 0);
            EXPECT_EQ(cast->mAimed, delivery == ESM4::SpellEffect::Target);
            EXPECT_EQ(cast->mTouch, delivery == ESM4::SpellEffect::Touch);
            if (cast->mAimed && !MWWorld::resolveOblivionScrollProjectile(store, book))
            {
                const bool telekinesis = enchantment->mEffects.size() == 1
                    && enchantment->mEffects.front().mId == ESM::fourCC("TELE");
                const auto key = ESM::FormKey::content("Oblivion.esm", book.mId.mIndex);
                EXPECT_EQ(bool(MWWorld::altarProjectile(store, key)), !telekinesis);
            }
        }
        RecordProperty("scrolls", total);
        RecordProperty("self", available[ESM4::SpellEffect::Self]);
        RecordProperty("touch", available[ESM4::SpellEffect::Touch]);
        RecordProperty("target", available[ESM4::SpellEffect::Target]);
        EXPECT_EQ(total, 307);
        EXPECT_EQ(available[ESM4::SpellEffect::Self], 112);
        EXPECT_EQ(available[ESM4::SpellEffect::Touch], 91);
        EXPECT_EQ(available[ESM4::SpellEffect::Target], 104);
    }

    // Opt in separately from the base-only tests. Report actual resolver decisions
    // to the offline audit without requiring unimplemented paths to succeed.
    std::vector<std::filesystem::path> coverageData()
    {
        if (const char* data = std::getenv("OBLIVION_COVERAGE_DATA"); data && *data)
            return { std::filesystem::path(data) };
        return {};
    }

    class InstalledOblivionResolvers : public testing::TestWithParam<std::filesystem::path>
    {
    };
    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(InstalledOblivionResolvers);
    INSTANTIATE_TEST_SUITE_P(Official, InstalledOblivionResolvers, testing::ValuesIn(coverageData()));

    TEST_P(InstalledOblivionResolvers, WinningInputs)
    {
        MWWorld::ESMStore store;
        std::map<std::string, int> indices;
        std::string order;
        for (const char* plugin : { "Oblivion.esm", "DLCShiveringIsles.esp", "DLCBattlehornCastle.esp",
                 "DLCFrostcrag.esp", "DLCHorseArmor.esp", "DLCMehrunesRazor.esp", "DLCOrrery.esp",
                 "DLCSpellTomes.esp", "DLCThievesDen.esp", "DLCVileLair.esp", "Knights.esp" })
        {
            auto file = std::make_unique<std::ifstream>(GetParam() / plugin, std::ios::binary);
            ASSERT_TRUE(*file) << plugin;
            ESM4::Reader reader(std::move(file), plugin, nullptr, nullptr, true);
            const int index = static_cast<int>(indices.size());
            indices.emplace(Misc::StringUtils::lowerCase(plugin), index);
            reader.setModIndex(index);
            reader.updateModIndices(indices);
            store.loadESM4(reader, nullptr);
            order += std::string(plugin) + ' ';
        }
        RecordProperty("plugins", order);

        std::map<std::string, std::string> results;
        std::size_t effects = 0;
        const auto inspect = [&]<class T>() {
            const auto& records = store.get<T>();
            for (const auto& record : records)
            {
                if (record.mFlags & ESM4::Rec_Deleted)
                    continue;
                const auto key = records.findFormKey(ESM::RefId(record.mId));
                ASSERT_TRUE(key);
                std::string result = "unprobed";
                if constexpr (std::is_same_v<T, ESM4::Spell>)
                {
                    ASSERT_TRUE(record.mData);
                    if (record.mData->mType != ESM4::SpellData::Ability
                        && record.mData->mType != ESM4::SpellData::Disease)
                        result = MWWorld::resolveAltarDelivery(store, *key, true) ? "delivery" : "no-delivery";
                }
                if constexpr (std::is_same_v<T, ESM4::Potion>)
                {
                    if (!MWWorld::mixtureEffects(store, *key, false).empty())
                        result = "drink";
                    else if (!MWWorld::mixtureEffects(store, *key, true).empty())
                        result = "poison";
                    else
                        result = "no-mixture";
                }
                if constexpr (std::is_same_v<T, ESM4::Book>)
                {
                    if (!(record.mData.flags & ESM4::Book::Flag_Scroll) || record.mEnchantment.isZeroOrUnset())
                        continue;
                    result = MWMechanics::resolvePlayerScrollCast(store, record) ? "scroll" : "no-scroll";
                }
                if constexpr (std::is_same_v<T, ESM4::Weapon>)
                {
                    if (record.mData.type == ESM4::WeaponType::Staff)
                    {
                        // No script host here. A scripted staff can take a separate path.
                        result = MWWorld::resolveOblivionStaffCastInputs(store, record) ? "staff" : "no-staff";
                    }
                    else if (record.mData.type == ESM4::WeaponType::Bow && !record.mEnchantment.isZeroOrUnset())
                        result = MWWorld::oblivionInstantBowEffects(store, record) ? "bow" : "no-bow";
                    else
                        continue;
                }
                if constexpr (std::is_same_v<T, ESM4::Enchantment>)
                {
                    ASSERT_TRUE(record.mData);
                    const auto type = static_cast<MWWorld::OblivionEnchantmentType>(record.mData->mType);
                    if (type == MWWorld::OblivionEnchantmentType::Apparel)
                    {
                        // Check one contribution at a time, so opposite effects cannot cancel.
                        const auto changed = std::ranges::count_if(record.mEffects, [](const auto& effect) {
                            std::array<float, ESM4::AV::Count> values{};
                            ESM4::addApparelModifiers(values, { &effect, 1 });
                            return std::ranges::any_of(values, [](float v) { return v != 0; });
                        });
                        result = !changed ? "no-modifier"
                            : changed == std::ssize(record.mEffects) ? "all-modifiers" : "some-modifiers";
                    }
                    else if (type == MWWorld::OblivionEnchantmentType::Weapon && ESM4::soulTrapStrike(record.mEffects))
                        result = "soul-trap";
                }
                result += "/";
                if constexpr (requires { record.mEffects; })
                {
                    for (const auto& effect : record.mEffects)
                    {
                        result += ESM4::supportsTimedMagic(effect) ? 'T'
                            : ESM4::isInstantEquipmentDamage(effect) ? 'I' : '-';
                        ++effects;
                    }
                }
                ASSERT_TRUE(results.emplace(key->serialize(), result).second);
            }
        };
        inspect.operator()<ESM4::Spell>();
        inspect.operator()<ESM4::Enchantment>();
        inspect.operator()<ESM4::Potion>();
        inspect.operator()<ESM4::Ingredient>();
        inspect.operator()<ESM4::SigilStone>();
        inspect.operator()<ESM4::Book>();
        inspect.operator()<ESM4::Weapon>();
        EXPECT_EQ(effects, 6270u);
        std::string inventory;
        for (const auto& [key, result] : results)
            inventory += key + '=' + result + ' ';
        RecordProperty("magic_inputs", inventory);

        // The AI chooses a spell from the creature's own list. Player delivery
        // support for the same SPEL does not imply that a creature can use it.
        store.setVisualAbilityRules(&MWWorld::scriptedVisualAbilities());
        std::map<std::string, std::string> creatureResults;
        const auto& creatures = store.get<ESM4::Creature>();
        for (const auto& record : creatures)
        {
            if (record.mFlags & ESM4::Rec_Deleted)
                continue;
            const auto key = creatures.findFormKey(ESM::RefId(record.mId));
            ASSERT_TRUE(key);
            const auto cast = MWWorld::resolveOblivionCreatureCombatSpell(store, *key);
            const auto passive = MWWorld::resolveOblivionCreaturePassiveAbilityInputs(store, *key);
            const auto contact = MWWorld::resolveOblivionCreatureContactSpellSources(store, *key);
            const auto result = (cast ? cast->mSpell.serialize() : "-") + "/"
                + (passive ? std::to_string(passive->size()) : "-") + "/"
                + (contact ? std::to_string(contact->size()) : "-");
            ASSERT_TRUE(creatureResults.emplace(key->serialize(), result).second);
        }
        EXPECT_EQ(creatureResults.size(), 992u);
        std::string creatureInventory;
        for (const auto& [key, result] : creatureResults)
            creatureInventory += key + '=' + result + ' ';
        RecordProperty("creature_inputs", creatureInventory);

        // phases.cpp skips an enabled placement when this check fails. Inventory
        // support independently of the random choice, including a valid empty draw.
        std::map<std::string, std::string> placementResults;
        const auto& lists = store.get<ESM4::LevelledCreature>();
        for (const auto& list : lists)
        {
            if (list.mFlags & ESM4::Rec_Deleted)
                continue;
            const auto key = lists.findFormKey(ESM::RefId(list.mId));
            ASSERT_TRUE(key);
            std::string result;
            for (const auto level : { 1, 5, 10, 20, 30, 50 })
            {
                try
                {
                    result += MWWorld::supportsOblivionLevelledPlacement(store, *key, level) ? 'Y' : 'N';
                }
                catch (const std::invalid_argument& error)
                {
                    if (std::string_view(error.what()) != "cyclic or excessive native leveled-list nesting")
                        throw;
                    result += 'C';
                }
            }
            ASSERT_TRUE(placementResults.emplace(key->serialize(), result).second);
        }
        EXPECT_EQ(placementResults.size(), 701u);
        std::string placementInventory;
        for (const auto& [key, result] : placementResults)
            placementInventory += key + '=' + result + ' ';
        RecordProperty("placement_inputs", placementInventory);
    }
}
