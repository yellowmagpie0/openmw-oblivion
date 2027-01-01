#ifndef OPENMW_MWWORLD_OBLIVIONCOMBATMAGIC_H
#define OPENMW_MWWORLD_OBLIVIONCOMBATMAGIC_H

#include <array>
#include <cstdint>
#include <optional>
#include <map>
#include <string>
#include <vector>
#include <components/esm/formkey.hpp>
#include <components/vfs/pathutil.hpp>
#include <games/oblivion/rules/potionattributes.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>
namespace ESM4 { struct EffectSetting; struct Enchantment; struct Potion; struct Ingredient; struct RuntimeState; struct Book; struct SpellCastState; struct Spell; struct SpellEffect; struct Weapon; struct RuntimeReferenceState; }
namespace MWBase { class World; }
namespace Oblivion::Ui { struct EffectLabels; }

namespace MWWorld
{
    class ESMStore;
    class InventoryStore;
    class Ptr;
    class ConstPtr;
    class World;
    class OblivionScriptManager;

    VFS::Path::Normalized oblivionMagicEffectModel(const ESM4::EffectSetting& effect);
    const ESM4::EffectSetting* resolveOblivionSelfFireWeakness(const ESMStore& store, const ESM4::Spell& spell);
    void playOblivionSelfCastEffect(World& world, const Ptr& caster, const ESM4::EffectSetting& effect);

    // Native INGR data/presentation and first-effect Player ingestion only.
    std::optional<ESM4::IngredientFatigueProfile> resolveOblivionIngredientFatigue(
        const ESMStore& store, const ESM4::Ingredient& ingredient);
    std::optional<ESM4::IngredientFatigueProfile> resolveOblivionIngredientHealthRestoration(
        const ESMStore& store, const ESM4::Ingredient& ingredient);
    bool consumeOblivionIngredient(MWBase::World& world, const Ptr& item, const Ptr& actor);
    std::size_t knownOblivionIngredientEffects(MWBase::World& world);
    std::string describeOblivionIngredient(MWBase::World& world, const ConstPtr& item);
    void validateOblivionIngredientRestoration(const ESMStore& store, const ESM4::RuntimeState& state);

    struct OblivionSpellPresentation
    {
        std::string mDescription;
        std::string mIcon;
        std::optional<float> mCost;
    };
    // Native display and cost inputs only; no selection, resource write or cast.
    OblivionSpellPresentation describeOblivionSpell(const ESMStore& store, const ESM4::Spell& spell,
        const std::array<std::int32_t, 6>& schoolSkills, std::int32_t luck);
    OblivionSpellPresentation describeOblivionSpell(const ESMStore& store, const ESM4::Spell& spell,
        const std::array<std::int32_t, 6>& schoolSkills, std::int32_t luck, const Oblivion::Ui::EffectLabels& labels);
    OblivionSpellPresentation describeOblivionPlayerSpell(MWBase::World& world, const ESM4::Spell& spell);
    bool supportsOblivionStarOfWest(const ESMStore& store, const ESM4::Spell& spell);
    bool supportsOblivionPilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell);
    bool releaseOblivionPilgrimsGrace(World& world, const ESM4::Spell& spell);
    bool supportsOblivionBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell);
    bool releaseOblivionBlessingOfTalos(World& world, const ESM4::Spell& spell);
    const ESM4::SpellEffect* resolveOblivionSummonHaskill(const ESM4::Spell& spell);
    const ESM4::SpellEffect* resolveOblivionScriptedGreaterPower(
        const ESM4::Spell& spell, const OblivionScriptManager* scripts);
    const ESM4::SpellEffect* resolveOblivionHerdirTorture(const ESM4::Spell& spell);
    const ESM4::SpellEffect* resolveOblivionXeddefenEmbraceScript(const ESM4::Spell& spell);
    void playOblivionSummonHaskillCastSound(World& world, const ESM4::SpellEffect& effect);
    struct OblivionBuoyancy
    {
        float mFeather;
        float mDuration;
    };
    std::optional<OblivionBuoyancy> resolveOblivionBuoyancy(const ESMStore& store, const ESM4::Spell& spell);
    bool releaseOblivionBuoyancy(World& world, const ESM4::Spell& spell, float power);

    // Complete admission for instant self restoration; no partial application.
    std::optional<std::array<float, 3>> resolveOblivionPotionRestoration(
        const ESMStore& store, const ESM4::Potion& potion);

    // Original Mead profile: two recoverable attribute drains and instant REFA2.
    // Resolution does not apply effects or spend inventory.
    std::optional<ESM4::PotionAttributeState> resolveOblivionPotionAttributes(
        const ESMStore& store, const ESM4::Potion& potion);
    bool consumeOblivionPotionAttributes(MWBase::World& world, const Ptr& item, const Ptr& actor);
    std::string describeOblivionPotion(MWBase::World& world, const ConstPtr& item);
    void validateOblivionPotionAttributes(const ESMStore& store, const ESM4::RuntimeState& state);
    bool consumeOblivionPotionLight(World& world, const Ptr& item, const Ptr& actor, const ESM4::Potion& potion);
    void validateOblivionPotionLight(const ESMStore& store, const ESM4::RuntimeState& state);
    bool consumeOblivionSharedPotionEffect(World& world, const Ptr& item, const Ptr& actor, const ESM4::Potion& potion);
    float oblivionPotionWaterBreathing(const Ptr& player);

    std::optional<std::array<float, 3>> resolveOblivionSpellRestoration(
        const ESMStore& store, const ESM4::Spell& spell);

    std::optional<float> resolveOblivionWornFireDamage(const ESMStore& store, const ESM4::Enchantment& enchantment);
    void updateOblivionWornFireDamage(World& world, const Ptr& actor, const ESM::FormKey& key, bool player, float duration);

    // Touch traps affect Player. An area impact records each exposed actor and
    // its damage multiplier, so moving away or reloading does not cancel the burn.
    struct OblivionEnvironmentalFire
    {
        ESM::FormKey mSpell;
        float mMagnitude = 0;
        float mDuration = 0;
        float mElapsed = 0;
        struct Target
        {
            float mScale;
            float mElapsed = 0;
            friend bool operator==(const Target&, const Target&) = default;
        };
        std::map<ESM::FormKey, Target> mTargets{};
        friend bool operator==(const OblivionEnvironmentalFire&, const OblivionEnvironmentalFire&) = default;
    };
    std::optional<OblivionEnvironmentalFire> resolveOblivionEnvironmentalFire(
        const ESMStore& store, const ESM4::Spell& spell);
    // The existing saved reference custom-state namespace retains the owned
    // effect. Absent fields mean no effect, including in older saves. Partial
    // or malformed ownership is rejected; unrelated reference state survives.
    std::optional<OblivionEnvironmentalFire> readOblivionEnvironmentalFire(
        const ESM4::RuntimeReferenceState& reference);
    void writeOblivionEnvironmentalFire(ESM4::RuntimeReferenceState& reference,
        const std::optional<OblivionEnvironmentalFire>& effect);

    struct OblivionTargetDamage
    {
        std::uint32_t mEffectCode;
        float mMagnitude;
        std::uint8_t mResistanceActorValue;
        float mProjectileSpeedFactor;
        std::string mModel;
    };

    // Reference custom state owns the recipient, caster and simulation timer independently of AVs.
    struct OblivionCharm
    {
        ESM::FormKey mSource;
        ESM::FormKey mCaster;
        float mMagnitude = 30;
        float mElapsed = 0;
        friend bool operator==(const OblivionCharm&, const OblivionCharm&) = default;
    };
    std::optional<OblivionTargetDamage> resolveOblivionVoiceOfEmperor(
        const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionTargetDamage> resolveOblivionDementiaBlessing(
        const ESMStore& store, const ESM4::Spell& spell);
    bool supportsOblivionCaptivate(const ESMStore& store, const ESM4::Spell& spell);
    bool isOblivionNonPlayerPassiveAbility(const ESM4::Spell& spell);
    bool isOblivionFatigueDamageAbility(const ESM4::Spell& spell);
    const ESM4::SpellEffect* resolveOblivionTouchRestoration(const ESM4::Spell& spell);
    bool releaseOblivionTouchRestoration(World& world, const ESM4::Spell& spell, float cost, float power, Ptr& recipient);
    std::vector<OblivionCharm> readOblivionCharms(const ESM4::RuntimeReferenceState& reference);
    void writeOblivionCharm(ESM4::RuntimeReferenceState& reference, const std::optional<OblivionCharm>& effect);
    const ESM4::EffectSetting* resolveOblivionAccessionSummon(const ESMStore& store, const ESM4::Spell& spell);

    // Derived membership only: timers and values remain in the current saved
    // reference. Writers adding effects to an existing row must invalidate.
    class OblivionReferenceEffectIndex
    {
        const ESM4::RuntimeState* mState = nullptr;
        const ESM4::RuntimeReferenceState* mStorage = nullptr;
        std::size_t mSize = 0;
        bool mValid = false;
        std::vector<ESM::FormKey> mFire;
        std::vector<ESM::FormKey> mCharm;
        std::vector<ESM::FormKey> mDemoralized;
        std::vector<ESM::FormKey> mSummons;
        void refresh(const ESM4::RuntimeState& state);

    public:
        void invalidate() noexcept { mValid = false; }
        const std::vector<ESM::FormKey>& fire(const ESM4::RuntimeState& state);
        const std::vector<ESM::FormKey>& charm(const ESM4::RuntimeState& state);
        const std::vector<ESM::FormKey>& demoralized(const ESM4::RuntimeState& state);
        const std::vector<ESM::FormKey>& summons(const ESM4::RuntimeState& state);
        void forgetFire(const ESM::FormKey& key);
        void forgetCharm(const ESM::FormKey& key);
        void forgetDemoralized(const ESM::FormKey& key);
        void forgetSummon(const ESM::FormKey& key);
    };
    std::int32_t oblivionCharmModifier(
        const ESM4::RuntimeReferenceState* owner, const ESM::FormKey& viewer);

    struct OblivionStaffCastInputs
    {
        ESM::FormKey mEnchantment;
        float mAuthoredChargeCost;
        float mMaximumCharge;
        OblivionTargetDamage mDamage;
    };

    // Admit complete instant, single-target elemental damage effects. These queries
    // resolve winning content only; they do not equip, spend charge or launch.
    std::optional<OblivionTargetDamage> resolveOblivionTargetSpellDamage(
        const ESMStore& store, const ESM4::Spell& spell);
    struct OblivionCreatureCombatSpell
    {
        ESM::FormKey mSpell;
        float mCost;
        OblivionTargetDamage mDamage;
        float mFatigueDamage;
    };
    std::optional<OblivionCreatureCombatSpell> resolveOblivionCreatureCombatSpell(
        const ESMStore& store, const ESM::FormKey& creature, const ESM::FormKey& selected = {});
    std::optional<OblivionTargetDamage> resolveOblivionOpenSpell(
        const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionTargetDamage> resolveOblivionScriptedUtilitySpell(
        const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionStaffCastInputs> resolveOblivionStaffCastInputs(
        const ESMStore& store, const ESM4::Weapon& weapon, const OblivionScriptManager* scripts = nullptr);
    const ESM4::SpellEffect* resolveOblivionVoiceOfSheogorath(const ESM4::Enchantment& enchantment);
    const ESM4::SpellEffect* resolveOblivionInstantScriptedStaff(const ESM4::Enchantment& enchantment);

    // Audited single-use BOOK/ENCH effects. Item selection is
    // independent of learned spells; the admitted cast owns its spent source.
    std::optional<OblivionTargetDamage> resolveOblivionScrollProjectile(const ESMStore& store, const ESM4::Book& book);
    const ESM4::SpellEffect* resolveOblivionTouchMagickaDamageScroll(const ESMStore& store, const ESM4::Book& book);
    bool releaseOblivionTouchMagickaDamageScroll(
        World& world, const ESM::FormKey& scroll, ESM::FormKey& hitTarget, ESM::FormKey& hitEffect);
    std::optional<ESM::FormKey> resolveOblivionScrollChameleon(const ESMStore& store, const ESM4::Book& book);
    bool supportsOblivionFrostShell(const ESMStore& store, const ESM4::Book& book);
    bool supportsOblivionSelfScroll(const ESMStore& store, const ESM4::Book& book);
    const ESM4::SpellEffect* resolveOblivionScriptedScroll(const ESMStore& store, const ESM4::Book& book);
    const ESM4::Enchantment* resolveOblivionTimedScroll(
        const ESMStore& store, const ESM4::Book& book, unsigned range = 0);
    // The menu can inspect and ready an enchanted scroll even when its
    // effect combination cannot be released by the current caster.
    const ESM4::Enchantment* resolveOblivionScrollEnchantment(const ESMStore& store, const ESM4::Book& book);
    bool supportsOblivionScrollCast(const ESMStore& store, const ESM4::Book& book);
    bool releaseOblivionSelfScroll(MWBase::World& world, const ESM::FormKey& scroll);
    void validateOblivionFortifyEffects(const ESMStore& store, const ESM4::RuntimeState& state);
    void validateOblivionSelfScrollEffects(const ESMStore& store, const ESM4::RuntimeState& state);
    std::string describeOblivionScroll(MWBase::World& world, const ConstPtr& item);
    bool selectOblivionScroll(MWBase::World& world, const Ptr& item, const Ptr& actor);
    void restoreOblivionScrollSelection(
        const ESMStore& store, const InventoryStore& loaded, InventoryStore& replacement);
    bool beginOblivionScrollCast(MWBase::World& world, const Ptr& item, ESM4::SpellCastState cast);

    // Winning TES4 store preflight for the narrow default self-PARA owner.
    // No forms, actor state, selected spells or RNG are changed. The caller
    // owns Oblivion profile dispatch and post-contact actor/caster eligibility.
    bool supportsOblivionDefaultCombatParalysis(const ESMStore& store);
}

#endif
