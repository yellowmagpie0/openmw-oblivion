#include <components/esm4/weapontype.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/actorvalueids.hpp>
#include "oblivioncombatdata.hpp"

#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatstylepolicy.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/magicapplication.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <vector>

namespace MWWorld
{
    const ESM4::EffectSetting* oblivionWeaponEffect(const ESMStore& store, std::uint32_t code)
    {
        const ESM4::EffectSetting* result = nullptr;
        std::set<ESM::FormId> seen;
        for (const auto& entry : store.get<ESM4::EffectSetting>())
            if (seen.insert(entry.mId).second)
                if (const auto* effect = store.get<ESM4::EffectSetting>().search(entry.mId);
                    effect && effect->mEffectCode == code)
                {
                    if (result) return nullptr;
                    result = effect;
                }
        return result;
    }

    std::optional<float> oblivionMagicItemCost(const ESMStore& store, std::span<const ESM4::SpellEffect> effects,
        std::span<const ESM4::GameSetting* const> settings)
    {
        std::vector<ESM4::WeaponEnchantmentCostEffect> costs;
        for (const auto& effect : effects)
        {
            const auto* setting = oblivionWeaponEffect(store, effect.mId);
            // SEFF has its own MGEF. Even a zero base cost contributes
            // the per-effect minimum to an automatically priced potion.
            if (!setting || !setting->mData || (effect.mScriptEffect && effect.mId != ESM::fourCC("SEFF")))
                return {};
            const auto flags = setting->mData->mFlags;
            costs.push_back({ setting->mData->mBaseCost, effect.mMagnitude, effect.mArea, effect.mDuration,
                effect.mRange, bool(flags & ESM4::EffectProfile::NoMagnitude),
                bool(flags & ESM4::EffectProfile::NoArea), bool(flags & ESM4::EffectProfile::NoDuration),
                bool(flags & ESM4::EffectProfile::SkipAutoCost) });
        }
        return ESM4::weaponEnchantmentCost({}, costs, ESM4::buildWeaponEnchantmentCostSettings(settings));
    }

    namespace
    {
        std::vector<const ESM4::GameSetting*> magicCostSettings(const ESMStore& store)
        {
            constexpr std::array names{ "fMagicAreaBaseCostMult", "fMagicDurMagBaseCostMult",
                "fMagicCostScale", "fMagicRangeTargetCostMult" };
            std::vector<const ESM4::GameSetting*> settings;
            for (const auto* name : names)
                if (const auto key = store.findEsm4FormKey(name))
                    if (const auto* setting = store.search<ESM4::GameSetting>(*key))
                        settings.push_back(setting);
            return settings;
        }
    }

    float oblivionMagicItemBaseCost(
        const ESMStore& store, std::span<const ESM4::SpellEffect> effects, float fallback)
    {
        try
        {
            return oblivionMagicItemCost(store, effects, magicCostSettings(store)).value_or(fallback);
        }
        catch (const std::invalid_argument&)
        {
            return fallback;
        }
        catch (const std::overflow_error&)
        {
            return fallback;
        }
    }

    std::optional<float> oblivionWeaponEnchantmentCost(const ESMStore& store, const ESM4::Enchantment& enchantment,
        std::span<const ESM4::GameSetting* const> settings)
    {
        if (!enchantment.mData || static_cast<MWWorld::OblivionEnchantmentType>(enchantment.mData->mType) != MWWorld::OblivionEnchantmentType::Weapon || (enchantment.mData->mFlags & ~1u))
            return {};
        if (enchantment.mData->mFlags & 1)
            return ESM4::weaponEnchantmentCost(enchantment.mData->mCost, {},
                ESM4::buildWeaponEnchantmentCostSettings(settings));
        return oblivionMagicItemCost(store, enchantment.mEffects, settings);
    }

    std::optional<OblivionInstantBowEffects> oblivionInstantBowEffects(const ESMStore& store, const ESM4::Weapon& bow)
    {
        OblivionInstantBowEffects result;
        if (bow.mEnchantment.isZeroOrUnset()) return result;
        const auto* enchantment = store.get<ESM4::Enchantment>().search(bow.mEnchantment);
        if (!enchantment || !enchantment->mData || static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) != MWWorld::OblivionEnchantmentType::Weapon
            || (enchantment->mData->mFlags & ~1u) || enchantment->mEffects.empty()) return {};
        // These effects travel with the charged bow and are applied at impact.
        if (ESM4::soulTrapStrike(enchantment->mEffects))
            return result;
        for (const auto& effect : enchantment->mEffects)
        {
            if (effect.mScriptEffect || effect.mRange != ESM4::SpellEffect::Touch || effect.mArea || effect.mDuration) return {};
            const auto* setting = oblivionWeaponEffect(store, effect.mId);
            if (!setting || !setting->mData || setting->mData->mResistanceActorValue != ESM4::AV::ResistMagic)
                return {};
            switch (effect.mId)
            {
                case ESM::fourCC("DGHE"):
                    if (effect.mActorValue != ESM4::AV::Health || setting->mData->mAssociatedData != ESM4::AV::Health)
                        return {};
                    result.mHealthDamage += effect.mMagnitude;
                    break;
                case ESM::fourCC("DGSP"):
                    if (effect.mActorValue != ESM4::AV::Magicka || setting->mData->mAssociatedData != ESM4::AV::Magicka)
                        return {};
                    result.mMagickaDamage += effect.mMagnitude;
                    break;
                // Shadowhunt's zero-duration Turn Undead and Weakness to Poison
                // contribute to charge cost but leave no lasting modifier.
                case ESM::fourCC("TURN"):
                case ESM::fourCC("WKPO"):
                    break;
                default:
                    return {};
            }
        }
        return result;
    }

    OblivionArrowLaunch resolveOblivionArrowLaunch(const ESMStore& store,
        ESM::GameProfile profile, const OblivionArrowLaunchInput& input)
    {
        if (profile != ESM::GameProfile::Oblivion)
            throw std::invalid_argument("native arrow launch requires the Oblivion profile");
        if (input.mBow.isNull() || input.mAmmunition.isNull())
            throw std::invalid_argument("native arrow launch requires stable item identities");
        const auto* bow = store.search<ESM4::Weapon>(input.mBow);
        const auto* ammunition = store.search<ESM4::Ammunition>(input.mAmmunition);
        if (!bow || bow->mData.type != ESM4::WeaponType::Bow || !ammunition)
            throw std::invalid_argument("native arrow launch requires a winning TES4 bow and ammunition");
        const float ammoDamage = ammunition->mData.mDamage;
        // TES4 AMMO DATA stores damage as uint16; later-game layouts use
        // float. Reject values incompatible with TES4 damage before narrowing.
        if (!std::isfinite(ammoDamage) || ammoDamage < 0
            || ammoDamage > std::numeric_limits<std::uint16_t>::max()
            || std::trunc(ammoDamage) != ammoDamage)
            throw std::invalid_argument("native ammunition damage is not uint16");

        std::vector<const ESM4::GameSetting*> settings;
        const auto& native = store.get<ESM4::GameSetting>();
        std::set<ESM::FormId> seen;
        for (const auto& setting : native)
            if (seen.insert(setting.mId).second)
                settings.push_back(native.search(setting.mId));

        const auto projectile = ESM4::buildProjectileSettings(settings);
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto fatigue = ESM4::buildBowFatigueSettings(settings);
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const float draw = input.mPlayer ? ESM4::bowDrawFraction(input.mBowTimer, projectile) : 1.f;
        const ESM4::ArrowDamageInput damage{input.mMarksman, input.mLuck, input.mAgility,
            bow->mData.damage, static_cast<std::uint16_t>(ammoDamage),
            input.mBowConditionRatio, input.mFatigueRatio, draw, input.mAttackBonus};
        return {input.mBow, input.mAmmunition, draw,
            ESM4::arrowLaunchDamage(damage, physical),
            ESM4::arrowLaunchSpeed(ammunition->mData.mSpeed, draw, projectile),
            ESM4::arrowGravityFactor(input.mMarksman, input.mLuck, draw, projectile, physical),
            ESM4::bowShotFatigue(input.mMasteryMarksman, fatigue, mastery), false, {}};
    }

    ESM4::CombatStyleDefaults buildOblivionCombatDefaults(const ESMStore& store)
    {
        std::vector<const ESM4::GameSetting*> settings;
        const auto& native = store.get<ESM4::GameSetting>();
        std::set<ESM::FormId> seen;
        for (const auto& setting : native)
            if (seen.insert(setting.mId).second)
                settings.push_back(native.search(setting.mId));
        return ESM4::buildCombatStyleDefaults(settings);
    }

    OblivionCombatPolicy resolveOblivionCombatPolicy(const ESMStore& store,
        const ESM::FormKey& actorBase, const ESM4::CombatStyleDefaults& defaults,
        const std::optional<ESM::FormKey>& styleOverride)
    {
        const auto fail = [&](const std::string& reason) {
            throw std::runtime_error("Native combat policy for " + actorBase.serialize() + ": " + reason);
        };
        ESM::FormId styleId;
        if (actorBase.isNull())
            fail("null actor base");
        if (const auto* npc = store.search<ESM4::Npc>(actorBase))
        {
            if (!npc->mIsTES4)
                fail("actor is not a TES4 NPC");
            styleId = npc->mCombatStyle;
        }
        else if (const auto* creature = store.search<ESM4::Creature>(actorBase))
        {
            // RNAM is a native attack input. The later-game CREA path does not
            // decode it; do not manufacture reach for unsupported actor data.
            if (!creature->mAttackReach)
                fail("creature has no native attack reach");
            styleId = creature->mCombatStyle;
        }
        else
            fail("missing or unsupported actor base");

        OblivionCombatPolicy result;
        result.mActorBase = actorBase;
        const ESM4::CombatStyle* style = nullptr;
        if (styleOverride)
        {
            result.mStyle = *styleOverride;
            if (!styleOverride->isNull())
                style = store.search<ESM4::CombatStyle>(*styleOverride);
        }
        else if (!styleId.isZeroOrUnset())
        {
            const auto& styles = store.get<ESM4::CombatStyle>();
            style = styles.search(styleId);
            const auto key = styles.findFormKey(ESM::RefId(styleId));
            if (!key)
                fail("missing, deleted or invalid combat style " + styleId.toString());
            result.mStyle = *key;
        }
        if (!result.mStyle.isNull() && (!style || (style->mFlags & ESM4::Rec_Deleted) || !style->mStandard))
            fail("missing, deleted or invalid combat style " + result.mStyle.serialize());
        result.mStandard = ESM4::resolveCombatStyleStandard(
            style ? &*style->mStandard : nullptr, defaults.mStandard);
        result.mAdvanced = ESM4::resolveCombatStyleAdvanced(style, defaults.mAdvanced);
        return result;
    }
    ESM4::DropExtraOwnerSelection resolveOblivionDropExtraOwner(const ESMStore& store,
        ESM::GameProfile profile, std::uint32_t nativeActorState, bool hasExistingOwner,
        bool cellHasOwner, std::int32_t basePrice)
    {
        if (profile != ESM::GameProfile::Oblivion)
            throw std::invalid_argument("native drop ownership requires the Oblivion profile");
        std::vector<const ESM4::GameSetting*> settings;
        const auto& native = store.get<ESM4::GameSetting>();
        std::set<ESM::FormId> seen;
        for (const auto& setting : native)
            if (seen.insert(setting.mId).second)
                settings.push_back(native.search(setting.mId));
        return ESM4::selectDropExtraOwner(nativeActorState, hasExistingOwner, cellHasOwner,
            basePrice, ESM4::buildDropExtraOwnerThreshold(settings));
    }

}
