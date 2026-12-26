#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadingr.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>
#include <components/esm4/loadench.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <components/esm4/loadgmst.hpp>
#include <limits>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/reader.hpp>
#include <components/toutf8/toutf8.hpp>

#include <gtest/gtest.h>
#include <bit>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <sstream>
#include <zlib.h>

namespace
{
    void put(std::vector<std::uint8_t>& data, std::size_t offset, std::uint32_t value)
    {
        for (unsigned i = 0; i < 4; ++i)
            data.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
    }
    template <typename T> void append(std::vector<std::uint8_t>& data, T value)
    {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        data.insert(data.end(), bytes, bytes + sizeof(T));
    }
    void sub(std::vector<std::uint8_t>& data, const char* type, const std::vector<std::uint8_t>& payload)
    {
        data.insert(data.end(), type, type + 4);
        append(data, static_cast<std::uint16_t>(payload.size()));
        data.insert(data.end(), payload.begin(), payload.end());
    }
    void record(std::vector<std::uint8_t>& data, const char* type, std::uint32_t flags,
        std::uint32_t id, const std::vector<std::uint8_t>& payload)
    {
        data.insert(data.end(), type, type + 4);
        append(data, static_cast<std::uint32_t>(payload.size()));
        append(data, flags);
        append(data, id);
        append(data, std::uint32_t{});
        data.insert(data.end(), payload.begin(), payload.end());
    }
    template <typename T = ESM4::Spell> T load(std::vector<std::uint8_t> payload, bool compressed = false,
        std::uint32_t flags = 0, float version = 1.f, const char* type = "SPEL")
    {
        std::vector<std::uint8_t> header, hedr, data;
        append(hedr, version);
        append(hedr, std::uint32_t{ 1 });
        append(hedr, std::uint32_t{ 0x800 });
        sub(header, "HEDR", hedr);
        record(data, "TES4", ESM4::Rec_ESM, 0, header);
        if (compressed)
        {
            uLongf length = compressBound(payload.size());
            std::vector<std::uint8_t> packed(length + 4);
            put(packed, 0, payload.size());
            if (compress(packed.data() + 4, &length, payload.data(), payload.size()) != Z_OK)
                throw std::runtime_error("test compression failed");
            packed.resize(length + 4);
            payload = std::move(packed);
            flags |= ESM4::Rec_Compressed;
        }
        record(data, type, flags, 0x800, payload);
        auto stream = std::make_unique<std::stringstream>(std::string(data.begin(), data.end()),
            std::ios::in | std::ios::binary);
        const ToUTF8::StatelessUtf8Encoder encoder(ToUTF8::WINDOWS_1252);
        ESM4::Reader reader(std::move(stream), "fixture.esm", nullptr, &encoder, true);
        if (!reader.getRecordHeader())
            throw std::runtime_error("test record missing");
        reader.getRecordData();
        T result{};
        result.load(reader);
        return result;
    }
}

namespace
{
    std::vector<std::uint8_t> spellInfo()
    {
        std::vector<std::uint8_t> data(16);
        put(data, 0, 4); put(data, 4, 123); put(data, 8, 2);
        data[12] = 1; data[13] = 0xa5; data[14] = 0xff; data[15] = 0x80;
        return data;
    }
    std::vector<std::uint8_t> effectInfo(const char* code = "FOSP")
    {
        std::vector<std::uint8_t> data(24);
        std::copy(code, code + 4, data.begin());
        put(data, 4, 50); put(data, 8, 3); put(data, 12, 7);
        put(data, 16, 0); put(data, 20, 9);
        return data;
    }
    std::vector<std::uint8_t> spellRecord()
    {
        std::vector<std::uint8_t> data;
        sub(data, "EDID", {'a', 'b', 0});
        sub(data, "FULL", {'s', 'p', 'e', 'l', 'l', 0});
        sub(data, "SPIT", spellInfo());
        sub(data, "EFID", {'F', 'O', 'S', 'P'});
        sub(data, "ZZZZ", {1, 2, 3});
        sub(data, "EFIT", effectInfo());
        return data;
    }
}

TEST(ESM4Spell, ReadsOrderedEffectsAndPreservesPaddingUnknownFieldsAndCompression)
{
    for (bool compressed : {false, true})
    {
        auto payload = spellRecord();
        sub(payload, "EFID", {'F', 'O', 'A', 'T'});
        auto second = effectInfo("FOAT"); put(second, 4, 10); put(second, 20, 5);
        sub(payload, "EFIT", second);
        const auto spell = load(payload, compressed);
        ASSERT_TRUE(spell.mData);
        EXPECT_EQ(spell.mEditorId, "ab"); EXPECT_EQ(spell.mFullName, "spell");
        EXPECT_EQ(spell.mData->mType, 4); EXPECT_EQ(spell.mData->mCost, 123);
        EXPECT_EQ(spell.mData->mLevel, 2); EXPECT_EQ(spell.mData->mFlags, 1);
        EXPECT_EQ(spell.mData->mPadding, (std::array<std::uint8_t, 3>{0xa5, 0xff, 0x80}));
        ASSERT_EQ(spell.mEffects.size(), 2);
        const auto& first = spell.mEffects[0];
        EXPECT_EQ(first.mId, ESM::fourCC("FOSP")); EXPECT_EQ(first.mMagnitude, 50);
        EXPECT_EQ(first.mArea, 3); EXPECT_EQ(first.mDuration, 7);
        EXPECT_EQ(first.mRange, 0); EXPECT_EQ(first.mActorValue, 9);
        EXPECT_FALSE(first.mScriptEffect);
        EXPECT_EQ(spell.mEffects[1].mId, ESM::fourCC("FOAT"));
        EXPECT_EQ(spell.mEffects[1].mMagnitude, 10); EXPECT_EQ(spell.mEffects[1].mActorValue, 5);
        ASSERT_EQ(spell.mSubRecords.size(), 8);
        EXPECT_EQ(spell.mSubRecords[4].mData, (std::vector<std::uint8_t>{1,2,3}));
    }
}

TEST(ESM4Spell, ReadsShortAndFullScriptEffectsWithoutConfusingSpellNameOrMagicCodeWithFormId)
{
    for (unsigned size : {4, 12, 16})
    {
        auto payload = spellRecord();
        sub(payload, "EFID", {'S', 'E', 'F', 'F'});
        sub(payload, "EFIT", effectInfo("SEFF"));
        std::vector<std::uint8_t> script(size);
        put(script, 0, 0x812);
        if (size >= 12) { put(script, 4, 3); put(script, 8, ESM::fourCC("FIDG")); }
        if (size == 16) {script[12] = 1; script[13] = 0xa5; script[14] = 0xff; script[15] = 0x80;}
        sub(payload, "SCIT", script); sub(payload, "FULL", {'e','f','f','e','c','t',0});
        const auto spell = load(payload, true);
        EXPECT_EQ(spell.mFullName, "spell");
        ASSERT_EQ(spell.mEffects.size(), 2);
        ASSERT_TRUE(spell.mEffects[1].mScriptEffect);
        const auto& effect = *spell.mEffects[1].mScriptEffect;
        EXPECT_EQ(effect.mScript, ESM::FormKey::content("fixture.esm", 0x812));
        EXPECT_EQ(effect.mName, "effect");
        EXPECT_EQ(effect.mSchool.has_value(), size >= 12);
        EXPECT_EQ(effect.mVisualEffect.has_value(), size >= 12);
        EXPECT_EQ(effect.mFlags.has_value(), size == 16);
        if (size >= 12) { EXPECT_EQ(effect.mSchool, 3); EXPECT_EQ(effect.mVisualEffect, ESM::fourCC("FIDG")); }
        if (size == 16) { EXPECT_EQ(effect.mFlags, 1); EXPECT_EQ(effect.mPadding, (std::array<std::uint8_t,3>{0xa5,0xff,0x80})); }
    }
}

TEST(ESM4Spell, RejectsTruncatedDuplicateUnpairedAndMismatchedFields)
{
    EXPECT_THROW(load({}), std::runtime_error);
    EXPECT_FALSE(load({}, false, ESM4::Rec_Deleted).mData);
    for (const auto& [tag, expected] : std::array<std::pair<const char*,unsigned>,3>{{{"SPIT",16},{"EFID",4},{"EFIT",24}}})
    {
        for (unsigned size=0; size<=26; ++size)
        {
            if (size == expected) continue;
            std::vector<std::uint8_t> payload;
            if (std::string(tag) != "SPIT") sub(payload, "SPIT", spellInfo());
            if (std::string(tag) == "EFIT") sub(payload, "EFID", {'F','O','S','P'});
            sub(payload, tag, std::vector<std::uint8_t>(size));
            EXPECT_THROW(load(payload), std::runtime_error) << tag << ':' << size;
        }
    }
    auto payload = spellRecord(); sub(payload, "SPIT", spellInfo()); EXPECT_THROW(load(payload), std::runtime_error);
    payload = spellRecord(); sub(payload, "EFIT", effectInfo()); EXPECT_THROW(load(payload), std::runtime_error);
    payload = spellRecord(); sub(payload, "EFID", {'F','O','S','P'}); EXPECT_THROW(load(payload), std::runtime_error);
    payload.clear(); sub(payload, "SPIT", spellInfo()); sub(payload, "EFID", {'F','O','A','T'});
    sub(payload, "EFIT", effectInfo()); EXPECT_THROW(load(payload), std::runtime_error);
    payload.clear(); sub(payload, "EFID", {'F','O','S','P'}); sub(payload, "EFID", {'F','O','S','P'});
    EXPECT_THROW(load(payload), std::runtime_error);
    for (unsigned size=0; size<=18; ++size)
    {
        if (size==4 || size==12 || size==16) continue;
        payload=spellRecord(); sub(payload, "SCIT", std::vector<std::uint8_t>(size));
        EXPECT_THROW(load(payload), std::runtime_error) << size;
    }
    payload.clear(); sub(payload, "SPIT", spellInfo()); sub(payload, "SCIT", std::vector<std::uint8_t>(4));
    EXPECT_THROW(load(payload), std::runtime_error);
    payload=spellRecord(); sub(payload, "SCIT", std::vector<std::uint8_t>(4)); sub(payload, "SCIT", std::vector<std::uint8_t>(4));
    EXPECT_THROW(load(payload), std::runtime_error);
    EXPECT_THROW(load(spellRecord(), false, 0, 1.7f), std::runtime_error);
}

TEST(ESM4Spell, PreservesUnknownNumericDomainsForExplicitRuntimePolicy)
{
    auto payload = spellRecord();
    auto info=spellInfo(); put(info, 0, 0xffffffff); put(info, 8, 0xdeadbeef);
    payload.clear(); sub(payload, "SPIT", info);
    sub(payload, "EFID", {'Z','Z','Z','Z'});
    auto effect=effectInfo("ZZZZ"); put(effect,16,0xffffffff); put(effect,20,0xffffffff);
    sub(payload,"EFIT",effect);
    const auto spell=load(payload);
    EXPECT_EQ(spell.mData->mType, 0xffffffff); EXPECT_EQ(spell.mData->mLevel, 0xdeadbeef);
    ASSERT_EQ(spell.mEffects.size(),1);
    EXPECT_EQ(spell.mEffects[0].mRange, 0xffffffff); EXPECT_EQ(spell.mEffects[0].mActorValue, 0xffffffff);
}

namespace
{
    std::vector<std::uint8_t> enchantmentInfo()
    {
        auto data = spellInfo();
        put(data, 0, 2); put(data, 4, 500); put(data, 8, 12);
        return data;
    }

    std::vector<std::uint8_t> enchantmentRecord()
    {
        std::vector<std::uint8_t> data;
        sub(data, "FULL", {'e', 'n', 'c', 'h', 0});
        sub(data, "ENIT", enchantmentInfo());
        sub(data, "EFID", {'F', 'I', 'D', 'G'});
        sub(data, "ZZZZ", {1, 2, 3});
        sub(data, "EFIT", effectInfo("FIDG"));
        return data;
    }

    ESM4::Enchantment loadEnchantment(std::vector<std::uint8_t> payload, bool compressed = false,
        std::uint32_t flags = 0, float version = 1.f)
    {
        return load<ESM4::Enchantment>(std::move(payload), compressed, flags, version, "ENCH");
    }
}

TEST(ESM4Enchantment, ReadsChargeCostOrderedEffectsAndPreservesRawPaddingAndCompression)
{
    for (bool compressed : {false, true})
    {
        auto payload = enchantmentRecord();
        sub(payload, "EFID", {'P', 'A', 'R', 'A'});
        sub(payload, "EFIT", effectInfo("PARA"));
        const auto value = loadEnchantment(payload, compressed);
        ASSERT_TRUE(value.mData);
        EXPECT_EQ(value.mData->mType, 2);
        EXPECT_EQ(value.mData->mCharge, 500);
        EXPECT_EQ(value.mData->mCost, 12);
        EXPECT_EQ(value.mData->mFlags, 1);
        EXPECT_EQ(value.mData->mPadding, (std::array<std::uint8_t, 3>{0xa5, 0xff, 0x80}));
        EXPECT_EQ(value.mFullName, "ench");
        ASSERT_EQ(value.mEffects.size(), 2);
        EXPECT_EQ(value.mEffects[0].mId, ESM::fourCC("FIDG"));
        EXPECT_EQ(value.mEffects[0].mMagnitude, 50);
        EXPECT_EQ(value.mEffects[0].mArea, 3);
        EXPECT_EQ(value.mEffects[0].mDuration, 7);
        EXPECT_EQ(value.mEffects[0].mRange, 0);
        EXPECT_EQ(value.mEffects[0].mActorValue, 9);
        EXPECT_EQ(value.mEffects[1].mId, ESM::fourCC("PARA"));
        ASSERT_EQ(value.mSubRecords.size(), 7);
        EXPECT_EQ(value.mSubRecords[3].mData, (std::vector<std::uint8_t>{1, 2, 3}));
    }
}

TEST(ESM4Enchantment, SharesScriptEffectDecodingAndKeepsNamesAndCodesDistinctFromReferences)
{
    for (unsigned size : {4, 12, 16})
    {
        auto payload = enchantmentRecord();
        sub(payload, "EFID", {'S', 'E', 'F', 'F'});
        sub(payload, "EFIT", effectInfo("SEFF"));
        std::vector<std::uint8_t> script(size);
        put(script, 0, 0x812);
        if (size >= 12) { put(script, 4, 3); put(script, 8, ESM::fourCC("FIDG")); }
        if (size == 16) { script[12] = 1; script[13] = 0xa5; }
        sub(payload, "SCIT", script);
        sub(payload, "FULL", {'s', 'c', 'r', 'i', 'p', 't', 0});
        const auto value = loadEnchantment(payload, true);
        EXPECT_EQ(value.mFullName, "ench");
        ASSERT_EQ(value.mEffects.size(), 2);
        ASSERT_TRUE(value.mEffects[1].mScriptEffect);
        const auto& effect = *value.mEffects[1].mScriptEffect;
        EXPECT_EQ(effect.mScript, ESM::FormKey::content("fixture.esm", 0x812));
        EXPECT_EQ(effect.mName, "script");
        EXPECT_EQ(effect.mSchool.has_value(), size >= 12);
        EXPECT_EQ(effect.mVisualEffect.has_value(), size >= 12);
        EXPECT_EQ(effect.mFlags.has_value(), size == 16);
        if (size >= 12) { EXPECT_EQ(effect.mVisualEffect, ESM::fourCC("FIDG")); }
        if (size == 16) { EXPECT_EQ(effect.mPadding[0], 0xa5); }
    }
}

TEST(ESM4Enchantment, RejectsMalformedMandatoryAndEffectFieldsButAllowsEmptyDeletion)
{
    EXPECT_THROW(loadEnchantment({}), std::runtime_error);
    EXPECT_FALSE(loadEnchantment({}, false, ESM4::Rec_Deleted).mData);
    for (const auto& [tag, expected] : std::array<std::pair<const char*, unsigned>, 3>{{
             {"ENIT", 16}, {"EFID", 4}, {"EFIT", 24}}})
    {
        for (unsigned size = 0; size <= 26; ++size)
        {
            if (size == expected) continue;
            std::vector<std::uint8_t> payload;
            if (std::string(tag) != "ENIT") sub(payload, "ENIT", enchantmentInfo());
            if (std::string(tag) == "EFIT") sub(payload, "EFID", {'F', 'I', 'D', 'G'});
            sub(payload, tag, std::vector<std::uint8_t>(size));
            EXPECT_THROW(loadEnchantment(payload), std::runtime_error) << tag << ':' << size;
        }
    }
    auto payload = enchantmentRecord(); sub(payload, "ENIT", enchantmentInfo());
    EXPECT_THROW(loadEnchantment(payload), std::runtime_error);
    payload = enchantmentRecord(); sub(payload, "EFID", {'F', 'I', 'D', 'G'});
    EXPECT_THROW(loadEnchantment(payload), std::runtime_error);
    payload.clear(); sub(payload, "ENIT", enchantmentInfo());
    sub(payload, "EFID", {'P', 'A', 'R', 'A'}); sub(payload, "EFIT", effectInfo("FIDG"));
    EXPECT_THROW(loadEnchantment(payload), std::runtime_error);
    payload = enchantmentRecord(); sub(payload, "SCIT", std::vector<std::uint8_t>(8));
    EXPECT_THROW(loadEnchantment(payload), std::runtime_error);
    payload = enchantmentRecord(); sub(payload, "SCIT", std::vector<std::uint8_t>(4));
    sub(payload, "SCIT", std::vector<std::uint8_t>(4));
    EXPECT_THROW(loadEnchantment(payload), std::runtime_error);
    EXPECT_THROW(loadEnchantment(enchantmentRecord(), false, 0, 1.7f), std::runtime_error);
}

TEST(ESM4Enchantment, PreservesUnknownTypeChargeCostFlagsAndEffectDomainsForRuntimeAdmission)
{
    auto info = enchantmentInfo();
    put(info, 0, 0xffffffff); put(info, 4, 0xffffffff); put(info, 8, 0xdeadbeef); info[12] = 0x80;
    std::vector<std::uint8_t> payload; sub(payload, "ENIT", info);
    sub(payload, "EFID", {'Z', 'Z', 'Z', 'Z'});
    auto effect = effectInfo("ZZZZ"); put(effect, 16, 0xffffffff); put(effect, 20, 0xffffffff);
    sub(payload, "EFIT", effect);
    const auto value = loadEnchantment(payload);
    EXPECT_EQ(value.mData->mType, 0xffffffff);
    EXPECT_EQ(value.mData->mCharge, 0xffffffff);
    EXPECT_EQ(value.mData->mCost, 0xdeadbeef);
    EXPECT_EQ(value.mData->mFlags, 0x80);
    ASSERT_EQ(value.mEffects.size(), 1);
    EXPECT_EQ(value.mEffects[0].mRange, 0xffffffff);
    EXPECT_EQ(value.mEffects[0].mActorValue, 0xffffffff);
}


TEST(ESM4WeaponEnchantment, UsesIndependentNativeFireCostsRatherThanStoredAutocalcOrActorSkill)
{
    ESM4::WeaponEnchantmentCostSettings settings;
    settings.mMagnitudeExponent = 1.28f;
    ESM4::WeaponEnchantmentCostEffect effect{7.5f, 5, 0, 0, 1};
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 5);
    EXPECT_EQ(ESM4::weaponEnchantmentCost(8, {&effect, 1}, settings), 8);
    effect.mMagnitude = 10;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 14);
    effect.mMagnitude = 0;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 1);
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {}, settings), 0);
    effect.mMagnitude = 5;
    std::array effects{effect, effect};
    effects[1].mMagnitude = 10;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, effects, settings), 19);
    effects[0].mNoCost = true;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, effects, settings), 14);
}

TEST(ESM4WeaponEnchantment, CostFlagsSettingsAndMalformedInputsRemainExplicit)
{
    ESM4::WeaponEnchantmentCostSettings settings{.5f, 1.f, 1.f, 2.f};
    ESM4::WeaponEnchantmentCostEffect effect{10.f, 4, 6, 3, 2};
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 720);
    effect.mNoArea = true;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 240);
    effect.mNoDuration = true;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 80);
    effect.mNoMagnitude = true;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 20);
    effect.mRange = 0;
    EXPECT_EQ(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), 10);
    effect.mRange = 3;
    EXPECT_THROW(ESM4::weaponEnchantmentCost(std::nullopt, {&effect, 1}, settings), std::invalid_argument);
    EXPECT_THROW(ESM4::weaponEnchantmentCost(0xffffffff, {}, settings), std::invalid_argument);
    settings.mMagnitudeExponent = std::numeric_limits<float>::infinity();
    EXPECT_THROW(ESM4::weaponEnchantmentCost(std::nullopt, {}, settings), std::invalid_argument);
}

TEST(ESM4WeaponEnchantment, WinningNativeCostSettingsUseVerifiedAbsentDefaults)
{
    const auto defaults = ESM4::buildWeaponEnchantmentCostSettings({});
    EXPECT_EQ(defaults.mMagnitudeExponent, 1.25f);
    EXPECT_EQ(defaults.mAreaMultiplier, .15f);
    EXPECT_EQ(defaults.mDurationMultiplier, .1f);
    EXPECT_EQ(defaults.mTargetMultiplier, 1.5f);
    ESM4::GameSetting setting{}; setting.mEditorId = "FMAGICCOSTSCALE"; setting.mData = 1.28f;
    std::array<const ESM4::GameSetting*, 1> inputs{&setting};
    EXPECT_EQ(ESM4::buildWeaponEnchantmentCostSettings(inputs).mMagnitudeExponent, 1.28f);
    setting.mData = std::int32_t{1};
    EXPECT_THROW(ESM4::buildWeaponEnchantmentCostSettings(inputs), std::invalid_argument);
    setting.mData = -1.f;
    EXPECT_THROW(ESM4::buildWeaponEnchantmentCostSettings(inputs), std::invalid_argument);
    setting.mData = 1.28f;
    std::array<const ESM4::GameSetting*, 2> duplicates{&setting, &setting};
    EXPECT_THROW(ESM4::buildWeaponEnchantmentCostSettings(duplicates), std::invalid_argument);
}

TEST(ESM4WeaponEnchantment, ChargeAvailabilityPreservesInsufficientExtrasAndSpendsFractionalChargeOnce)
{
    const auto full = ESM4::weaponEnchantmentCharge(-1, 20, 5);
    EXPECT_TRUE(full.mAvailable); EXPECT_EQ(full.mAfter, 15);
    const auto fractional = ESM4::weaponEnchantmentCharge(5.5f, 20, 5);
    EXPECT_TRUE(fractional.mAvailable); EXPECT_EQ(fractional.mAfter, .5f);
    EXPECT_EQ(ESM4::weaponEnchantmentCharge(5, 20, 5).mAfter, 0);
    const auto insufficient = ESM4::weaponEnchantmentCharge(4.5f, 20, 5);
    EXPECT_FALSE(insufficient.mAvailable); EXPECT_FALSE(insufficient.mAfter);
    const auto absentInsufficient = ESM4::weaponEnchantmentCharge(-1, 4, 5);
    EXPECT_FALSE(absentInsufficient.mAvailable); EXPECT_FALSE(absentInsufficient.mAfter);
    EXPECT_EQ(ESM4::weaponEnchantmentCharge(0, 20, 0).mAfter, 0);
    EXPECT_THROW(ESM4::weaponEnchantmentCharge(-2, 20, 5), std::invalid_argument);
    EXPECT_THROW(ESM4::weaponEnchantmentCharge(5, -1, 5), std::invalid_argument);
    EXPECT_THROW(ESM4::weaponEnchantmentCharge(5, 20, -1), std::invalid_argument);
    EXPECT_THROW(ESM4::weaponEnchantmentCharge(std::numeric_limits<float>::quiet_NaN(), 20, 5), std::invalid_argument);
}

TEST(ESM4Potion, ReadsOrderedRestoreEffectsAndCompression)
{
    for (bool compressed : {false, true})
    {
        std::vector<std::uint8_t> payload;
        sub(payload, "FULL", {'H', 'e', 'a', 'l', 0});
        sub(payload, "EFID", {'R', 'E', 'H', 'E'});
        auto health = effectInfo("REHE");
        put(health, 4, 20); put(health, 8, 0); put(health, 12, 0); put(health, 20, 8);
        sub(payload, "EFIT", health);
        sub(payload, "EFID", {'R', 'E', 'S', 'P'});
        auto magicka = effectInfo("RESP"); put(magicka, 4, 50);
        sub(payload, "EFIT", magicka);
        const auto potion = load<ESM4::Potion>(payload, compressed, 0, 1.f, "ALCH");
        ASSERT_EQ(potion.mEffects.size(), 2u);
        EXPECT_EQ(potion.mFullName, "Heal");
        EXPECT_EQ(potion.mEffects[0].mId, ESM::fourCC("REHE"));
        EXPECT_EQ(potion.mEffects[0].mMagnitude, 20u);
        EXPECT_EQ(potion.mEffects[0].mDuration, 0u);
        EXPECT_EQ(potion.mEffects[0].mActorValue, 8u);
        EXPECT_EQ(potion.mEffects[1].mId, ESM::fourCC("RESP"));
        EXPECT_EQ(potion.mEffects[1].mMagnitude, 50u);
    }
}

TEST(ESM4Potion, RejectsUnpairedMismatchedAndTruncatedEffects)
{
    std::vector<std::uint8_t> payload;
    sub(payload, "EFID", {'R', 'E', 'H', 'E'});
    EXPECT_THROW(load<ESM4::Potion>(payload), std::runtime_error);
    auto mismatch = payload;
    sub(mismatch, "EFIT", effectInfo("RESP"));
    EXPECT_THROW(load<ESM4::Potion>(mismatch), std::runtime_error);
    auto truncated = payload;
    sub(truncated, "EFIT", {1, 2, 3});
    EXPECT_THROW(load<ESM4::Potion>(truncated), std::runtime_error);
    sub(payload, "EFID", {'R', 'E', 'H', 'E'});
    EXPECT_THROW(load<ESM4::Potion>(payload), std::runtime_error);
}

TEST(ESM4Potion, KeepsScriptEffectNameSeparateFromPotionName)
{
    std::vector<std::uint8_t> payload;
    sub(payload, "FULL", {'P', 'o', 't', 'i', 'o', 'n', 0});
    sub(payload, "EFID", {'S', 'E', 'F', 'F'});
    sub(payload, "EFIT", effectInfo("SEFF"));
    sub(payload, "SCIT", std::vector<std::uint8_t>(4));
    sub(payload, "FULL", {'E', 'f', 'f', 'e', 'c', 't', 0});
    const auto potion = load<ESM4::Potion>(payload);
    EXPECT_EQ(potion.mFullName, "Potion");
    ASSERT_EQ(potion.mEffects.size(), 1u);
    ASSERT_TRUE(potion.mEffects[0].mScriptEffect);
    EXPECT_EQ(potion.mEffects[0].mScriptEffect->mName, "Effect");
}

// Authored values from original Lettuce033681; runtime potency is separate.
TEST(ESM4Ingredient, RetainsOriginalFirstEffectAndRejectsMalformedWire)
{
    std::vector<std::uint8_t> payload;
    sub(payload, "FULL", {'L','e','t','t','u','c','e',0});
    sub(payload, "DATA", {0,0,0,0x3f}); // original weight .5
    sub(payload, "ENIT", {1,0,0,0,3,0,0,0}); // original value1, flags3
    sub(payload, "EFID", {'R','E','F','A'});
    auto info = effectInfo("REFA");
    put(info, 4, 15); put(info, 8, 0); put(info, 12, 1); put(info, 16, 0); put(info, 20, 10);
    auto valid = payload; sub(valid, "EFIT", info);
    for (bool compressed : {false, true})
    {
        const auto ingredient = load<ESM4::Ingredient>(valid, compressed, 0, 1.f, "INGR");
        ASSERT_EQ(ingredient.mEffects.size(), 1u);
        EXPECT_EQ(ingredient.mFullName, "Lettuce");
        EXPECT_EQ(ingredient.mData.value, 1u);
        EXPECT_FLOAT_EQ(ingredient.mData.weight, .5f);
        EXPECT_EQ(ingredient.mEffects[0].mId, ESM::fourCC("REFA"));
        EXPECT_EQ(ingredient.mEffects[0].mMagnitude, 15u);
        EXPECT_EQ(ingredient.mEffects[0].mDuration, 1u);
        EXPECT_EQ(ingredient.mEffects[0].mActorValue, 10u);
    }
    EXPECT_THROW(load<ESM4::Ingredient>(payload), std::runtime_error);
    auto truncated = payload; sub(truncated, "EFIT", {1,2,3});
    EXPECT_THROW(load<ESM4::Ingredient>(truncated), std::runtime_error);
    auto mismatched = payload; sub(mismatched, "EFIT", effectInfo("REHE"));
    EXPECT_THROW(load<ESM4::Ingredient>(mismatched), std::runtime_error);
}

TEST(ESM4Ingredient, RestorationAdvancesOnlyRemainingOneSecond)
{
    const auto first = ESM4::advanceIngredientRestoration(0, .25f);
    EXPECT_FLOAT_EQ(first.mAmount, 1.25f);
    EXPECT_FALSE(first.mFinished);
    const auto rest = ESM4::advanceIngredientRestoration(first.mElapsed, 10.f);
    EXPECT_FLOAT_EQ(rest.mAmount, 3.75f);
    EXPECT_TRUE(rest.mFinished);
    EXPECT_FLOAT_EQ(first.mAmount + rest.mAmount, 5.f);
    EXPECT_EQ(ESM4::advanceIngredientRestoration(.25f, 0.f).mAmount, 0.f);
    EXPECT_THROW(ESM4::advanceIngredientRestoration(1.f, 0.f), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientRestoration(0.f, -1.f), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientRestoration(std::numeric_limits<float>::quiet_NaN(), 0.f), std::invalid_argument);
}

TEST(ESM4Ingredient, NoviceDamageResumesOnlyRemainingThreeSeconds)
{
    const auto profile = ESM4::NoviceIngredientFatigueDamage;
    const auto first = ESM4::advanceIngredientFatigue(0, .25f, profile);
    EXPECT_FLOAT_EQ(first.mAmount, -.25f);
    EXPECT_FALSE(first.mFinished);
    const auto remaining = ESM4::advanceIngredientFatigue(first.mElapsed, 20.f, profile);
    EXPECT_FLOAT_EQ(remaining.mAmount, -2.75f);
    EXPECT_TRUE(remaining.mFinished);
    EXPECT_FLOAT_EQ(first.mAmount + remaining.mAmount, -3.f);
    EXPECT_EQ(ESM4::advanceIngredientFatigue(2.f, 0.f, profile).mAmount, 0.f);
    EXPECT_THROW(ESM4::advanceIngredientFatigue(3.f, 0.f, profile), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientFatigue(0.f, 1.f, {-5.f, 1.f}), std::invalid_argument);
}

TEST(ESM4Ingredient, OriginalNoviceHealthRestorationResumesRemainingThreeSecondsOnly)
{
    const auto first = ESM4::advanceIngredientHealthRestoration(0, .5f);
    const auto rest = ESM4::advanceIngredientHealthRestoration(first.mElapsed, 20.f);
    EXPECT_FLOAT_EQ(first.mAmount, .5f);
    EXPECT_FALSE(first.mFinished);
    EXPECT_FLOAT_EQ(rest.mAmount, 2.5f);
    EXPECT_TRUE(rest.mFinished);
    EXPECT_FLOAT_EQ(first.mAmount + rest.mAmount, 3.f);
    EXPECT_FLOAT_EQ(ESM4::advanceIngredientHealthRestoration(.5f, 0).mAmount, 0.f);
    EXPECT_THROW(ESM4::advanceIngredientHealthRestoration(3.f, 0), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientHealthRestoration(0, -1.f), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientHealthRestoration(
        std::numeric_limits<float>::quiet_NaN(), 0), std::invalid_argument);
    EXPECT_THROW(ESM4::advanceIngredientFatigue(0, 1, ESM4::NoviceIngredientHealthRestoration),
        std::invalid_argument); // Do not widen Fatigue admission to this Health profile.
}

TEST(ESM4Ingredient, WortcraftDoseSurvivesInterruptedDelivery)
{
    constexpr std::array totals{3.f, 12.f, 18.f, 30.f, 36.f};
    for (std::size_t i = 0; i < totals.size(); ++i)
    {
        const auto dose = ESM4::WortcraftFatigueDamage.at(i);
        const auto first = ESM4::advanceIngredientFatigue(0.f, 2.5f, dose);
        const auto rest = ESM4::advanceIngredientFatigue(first.mElapsed, 60.f, dose);
        EXPECT_TRUE(rest.mFinished);
        EXPECT_FLOAT_EQ(first.mAmount + rest.mAmount, -totals[i]);
    }
    const auto master = ESM4::WortcraftHealthRestoration.back();
    EXPECT_FLOAT_EQ(ESM4::advanceIngredientHealthRestoration(0, 60, master).mAmount, 18.f);
    EXPECT_THROW(ESM4::advanceIngredientHealthRestoration(0, 1, {3.f, 12.f}), std::invalid_argument);
}

TEST(ESM4SigilStone, DecodesBothChoicesAndChecksPairedEffects)
{
    std::vector<std::uint8_t> payload;
    sub(payload, "FULL", { 'S', 0 });
    sub(payload, "DATA", { 30, 100, 0, 0, 0, 0, 0, 0, 0 });
    auto weapon = effectInfo("FIDG");
    put(weapon, 16, ESM4::SpellEffect::Touch);
    sub(payload, "EFID", { 'F', 'I', 'D', 'G' });
    sub(payload, "EFIT", weapon);
    sub(payload, "EFID", { 'F', 'O', 'S', 'P' });
    sub(payload, "EFIT", effectInfo());
    const auto read = [&] { return load<ESM4::SigilStone>(payload, true, 0, 1.f, "SGST"); };
    const auto stone = read();
    EXPECT_EQ(stone.mFullName, "S");
    EXPECT_EQ(stone.mData.uses, 30);
    EXPECT_EQ(stone.mData.value, 100);
    ASSERT_EQ(stone.mEffects.size(), 2);
    EXPECT_EQ(stone.mEffects[0].mRange, ESM4::SpellEffect::Touch);
    EXPECT_EQ(stone.mEffects[0].mId, ESM::fourCC("FIDG"));
    EXPECT_EQ(stone.mEffects[1].mRange, ESM4::SpellEffect::Self);
    EXPECT_EQ(stone.mEffects[1].mActorValue, 9);
    sub(payload, "EFID", { 'F', 'O', 'S', 'P' });
    EXPECT_THROW(read(), std::runtime_error);
}
