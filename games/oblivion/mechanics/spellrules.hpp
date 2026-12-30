#pragma once

#include <components/esm4/actorvalueids.hpp>
#include <string_view>
#include <components/esm/refid.hpp>

namespace ESM4 { struct RuntimePotionLight; }

#include "oblivioncombatmagic.hpp"

namespace MWWorld::SpellRules
{
    inline constexpr std::uint8_t sDisallowAbsorbReflect = 0x40;
    struct WizardsFury
    {
        const ESM4::SpellEffect& mFire;
        OblivionTargetDamage mFrost;
        OblivionTargetDamage mShock;
    };

    struct AreaFire
    {
        const ESM4::SpellEffect& mImpact;
        const ESM4::SpellEffect& mBurn;
    };

    inline constexpr std::string_view sDemoralizedPrefix = "native.demoralize.";
    inline constexpr std::string_view sCharmPrefix = "native.charm.";
    inline constexpr std::string_view sSummonSpell = "native.summon.spell";
    inline constexpr std::string_view sSummonRemaining = "native.summon.remaining";

    struct AccessionSummon
    {
        ESM::FormKey mSpell;
        double mRemaining;
    };

    struct PlayerSummon
    {
        const ESM4::EffectSetting& mDefinition;
        unsigned mDuration;
    };

    std::optional<PlayerSummon> resolvePlayerSummon(const ESMStore& store, const ESM::FormKey& source);
    bool placePlayerSummon(World& world, const ESM::FormKey& source, const PlayerSummon& summon);
    void breakTimedInvisibility(World& world, const Ptr& actor);

    const ESM4::EffectSetting* ingredientEffectDefinition(const ESMStore& store, std::uint32_t code);
    bool ingredientCuresDisease(const ESMStore& store, const ESM4::Ingredient& ingredient);
    float talosAttributeMagnitude(const ESM4::SpellEffect& effect);
    std::optional<std::array<float, 3>> resolveInstantRestoration(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, std::uint32_t range = 0,
        std::uint32_t area = 0);
    const ESM4::SpellEffect* weakFireballEffect(const ESM4::Spell& spell);
    const ESM4::EffectSetting* resolveTravenImmolation(const ESMStore& store, const ESM4::Spell& spell);
    std::optional<AreaFire> areaFire(const ESM4::Spell& spell);
    bool isSpellMarker(const ESMStore& store, const ESM::FormKey& key);
    const ESM4::SpellEffect* instantEnvironmentalArea(const ESM4::Spell& spell);
    std::optional<ESM4::AV::Id> elementalResistance(std::uint32_t effect);
    int projectileDamageResistance(std::uint32_t effect);
    std::optional<WizardsFury> resolveWizardsFury(const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionTargetDamage> environmentalProjectile(const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionTargetDamage> resolveUtilityProjectile(
        const ESM4::EffectSetting& definition, const ESM4::SpellEffect& effect, std::uint8_t resistance);
    std::optional<OblivionTargetDamage> resolveOpenProjectile(const ESMStore& store, const ESM4::SpellEffect& effect);
    const ESM4::Enchantment* resolveDeliveredScroll(const ESMStore& store, const ESM4::Book& book, unsigned range);
    bool supportsCharmDelivery(const ESMStore& store, const ESM4::SpellEffect& effect);
    bool supportsOpenDelivery(const ESMStore& store, const ESM4::SpellEffect& effect);
    bool hasDemoralize(const ESM4::RuntimeReferenceState& reference);
    std::optional<AccessionSummon> readAccessionSummon(const ESM4::RuntimeReferenceState& reference);
    const ESM4::Enchantment* resolveSingleScrollEnchantment(const ESMStore& store, const ESM4::Book& book);
    bool isTimedShockStaff(const ESM4::Enchantment& enchantment);
    std::optional<OblivionTargetDamage> resolveStaffProjectile(
        const ESMStore& store, const ESM4::Enchantment& enchantment, const OblivionScriptManager* scripts);
    struct SharedPotionEffect
    {
        ESM::RefId mId;
        std::string_view mName;
        std::uint32_t mDuration;
    };

    std::optional<SharedPotionEffect> resolveSharedPotionEffect(const ESMStore& store, const ESM4::Potion& potion);
    std::optional<ESM4::RuntimePotionLight> resolvePotionLight(const ESMStore& store, const ESM4::Potion& potion);
    std::optional<OblivionTargetDamage> resolveTargetDamage(const ESMStore& store,
        const std::vector<ESM4::SpellEffect>& effects, bool staff = false, bool areaImpact = false);
    const ESM4::EffectSetting* resolvePilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell);
    const ESM4::EffectSetting* resolveBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell);
    const ESM4::EffectSetting* charmDefinition(const ESMStore& store, const ESM4::SpellEffect& effect);
    void validateCharm(const OblivionCharm& effect);
}
