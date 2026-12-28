#pragma once

#include "magiccaster.hpp"
#include "weaponenchantment.hpp"

#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>

#include <array>
#include <bit>
#include <optional>
#include <span>

namespace ESM4
{
    enum class AltarKind { Spell, Weapon, Apparel };

    struct AltarSettings
    {
        SpellCostSettings mSpells;
        WeaponEnchantmentCostSettings mEnchantments;
        std::array<int, 6> mSkills{};
        int mLuck = 50;
        float mSpellGold = 3.f;
        float mEnchantGold = 10.f;
        std::array<int, 4> mRankCosts{ 26, 63, 150, 400 };
        std::array<unsigned, 5> mSoulValues{ 150, 300, 800, 1200, 1600 };
        unsigned soulLevel(unsigned soul) const;
        int enchantmentLimit(unsigned soul) const;
        bool meetsSpellRank(unsigned school, unsigned rank) const;
    };

    struct EnchantmentFactors
    {
        float mEnchantment = 0;
        float mBarter = 0;
    };

    struct MagicDesign
    {
        static constexpr std::uint32_t Spellmaking = 0x800;
        static constexpr std::uint32_t Enchanting = 0x1000;
        static constexpr std::uint32_t UseSkill = 0x80000;
        static constexpr std::uint32_t UseAttribute = 0x100000;

        std::uint32_t mCode = 0;
        std::uint32_t mFlags = 0;
        std::uint32_t mActorValue = 0;
        std::uint32_t mSchool = 0;
        float mBaseCost = 0;
        EnchantmentFactors mFactors{};

        bool allows(AltarKind kind) const;
        bool allowsRange(AltarKind kind, unsigned range) const;
        bool hasRangeChoice(AltarKind kind) const
        {
            constexpr auto ranges = EffectProfile::AllowSelf | EffectProfile::AllowTouch | EffectProfile::AllowTarget;
            return kind == AltarKind::Spell && std::popcount(mFlags & ranges) > 1;
        }
        bool sameEffect(const SpellEffect& a, const SpellEffect& b) const;
        SpellEffect initial(AltarKind kind, unsigned soul, const AltarSettings& settings = {}) const;
        bool accepts(const SpellEffect& effect, AltarKind kind, unsigned soul, const AltarSettings& settings = {}) const;
    };

    struct DesignQuote
    {
        int mCost = 0;
        int mGold = 0;
        int mUses = 0;
        unsigned mSchool = 0;
        unsigned mRank = 0;
        bool mAffordableCharge = true;
        int mMaximumCost = 0;

        friend bool operator==(const DesignQuote&, const DesignQuote&) = default;
    };

    // The same quote is used by the effect editor, the altar and the final debit.
    std::optional<DesignQuote> designQuote(AltarKind kind, unsigned soul, std::span<const MagicDesign> known,
        std::span<const SpellEffect> effects, const AltarSettings& settings);
    std::optional<DesignQuote> stoneQuote(AltarKind kind, unsigned uses, std::span<const MagicDesign> definitions,
        std::span<const SpellEffect> effects, const WeaponEnchantmentCostSettings& settings);
}
