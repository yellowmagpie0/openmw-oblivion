#ifndef OPENMW_MWWORLD_OBLIVIONCOMBATDATA_H
#define OPENMW_MWWORLD_OBLIVIONCOMBATDATA_H

#include <components/esm/formkey.hpp>
#include <components/esm/gameprofile.hpp>
#include <games/oblivion/rules/combatsettings.hpp>

namespace ESM4
{
    struct Enchantment;
    struct EffectSetting;
    struct SpellEffect;
    struct Weapon;
}

namespace MWWorld
{
    class ESMStore;

    enum class OblivionEnchantmentType : std::uint32_t
    {
        Scroll = 0,
        Staff = 1,
        Weapon = 2,
        Apparel = 3,
    };

    struct OblivionCombatPolicy
    {
        ESM::FormKey mActorBase;
        // Null identifies the native default style, not an unresolved record.
        ESM::FormKey mStyle;
        ESM4::CombatStyleStandard mStandard;
        ESM4::CombatStyleAdvanced mAdvanced;
    };

    const ESM4::EffectSetting* oblivionWeaponEffect(const ESMStore& store, std::uint32_t code);
    std::optional<float> oblivionMagicItemCost(const ESMStore& store, std::span<const ESM4::SpellEffect> effects,
        std::span<const ESM4::GameSetting* const> settings);
    // Unadjusted cost using the winning content settings. Unpriced or
    // invalid effects use the caller's display or valuation fallback.
    float oblivionMagicItemBaseCost(
        const ESMStore& store, std::span<const ESM4::SpellEffect> effects, float fallback);
    std::optional<float> oblivionWeaponEnchantmentCost(const ESMStore& store, const ESM4::Enchantment& enchantment,
        std::span<const ESM4::GameSetting* const> settings);

    struct OblivionInstantBowEffects
    {
        float mHealthDamage = 0;
        float mMagickaDamage = 0;
    };
    std::optional<OblivionInstantBowEffects> oblivionInstantBowEffects(const ESMStore& store, const ESM4::Weapon& bow);

    struct OblivionArrowLaunchInput
    {
        ESM::FormKey mBow;
        ESM::FormKey mAmmunition;
        bool mPlayer;
        float mBowTimer;
        std::int32_t mMarksman; // Damage/gravity: truncated native float query.
        std::int32_t mLuck;
        std::int32_t mAgility;
        float mBowConditionRatio;
        float mFatigueRatio;
        std::int32_t mMasteryMarksman; // Separate native integer AV query.
        std::int32_t mAttackBonus = 0;
    };

    struct OblivionArrowLaunch
    {
        ESM::FormKey mBow;
        ESM::FormKey mAmmunition;
        float mDrawFraction;
        float mDamage;
        float mSpeed;
        float mGravityFactor;
        float mShotFatigueDebit;
        bool mEnchanted = false;
        ESM::FormKey mPoison;
    };

    // Read-only launch snapshot from winning TES4 records and caller-resolved
    // native AVs/condition. Sample before the per-shot fatigue debit. NPCs
    // supply full draw and do not read the player timer. This neither admits
    // release nor consumes ammunition, creates a projectile or applies damage.
    OblivionArrowLaunch resolveOblivionArrowLaunch(const ESMStore& store,
        ESM::GameProfile profile, const OblivionArrowLaunchInput& input);

    ESM4::CombatStyleDefaults buildOblivionCombatDefaults(const ESMStore& store);
    OblivionCombatPolicy resolveOblivionCombatPolicy(const ESMStore& store,
        const ESM::FormKey& actorBase, const ESM4::CombatStyleDefaults& defaults,
        const std::optional<ESM::FormKey>& styleOverride = std::nullopt);
    ESM4::DropExtraOwnerSelection resolveOblivionDropExtraOwner(const ESMStore& store,
        ESM::GameProfile profile, std::uint32_t nativeActorState, bool hasExistingOwner,
        bool cellHasOwner, std::int32_t basePrice);

}

#endif
