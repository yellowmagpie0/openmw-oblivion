#pragma once

#include <cstdint>

namespace ESM4::SaveVersion
{
    // First wire version carrying each feature. These IDs are persistent, including
    // the gap at 130. Multiple features can start in the same version.
    inline constexpr std::uint32_t ScriptInstances = 2;
    inline constexpr std::uint32_t PlayerMetadata = 3;
    inline constexpr std::uint32_t InventoryExtras = 4;
    inline constexpr std::uint32_t ActorAI = 5;
    inline constexpr std::uint32_t PackageEvents = 6;
    inline constexpr std::uint32_t DoorAnimation = 7;
    inline constexpr std::uint32_t PhysicalActions = 8;
    inline constexpr std::uint32_t ActorValues = 9;
    inline constexpr std::uint32_t PlayerFormValues = 10;
    inline constexpr std::uint32_t ActorBases = 11;
    inline constexpr std::uint32_t ActorLife = 12;
    inline constexpr std::uint32_t DeathCounts = 13;
    inline constexpr std::uint32_t ActorBreath = 14;
    inline constexpr std::uint32_t CombatEngagements = 15;
    inline constexpr std::uint32_t ActorClocks = 16;
    inline constexpr std::uint32_t NonPlayerHealth = 17;
    inline constexpr std::uint32_t PassiveAbilities = 18;
    inline constexpr std::uint32_t InitialAbilityMagnitude = 19;
    inline constexpr std::uint32_t PhysicalActionOwners = 20;
    inline constexpr std::uint32_t MeleeStates = 21;
    inline constexpr std::uint32_t OrdinaryMeleePhase = 22;
    inline constexpr std::uint32_t AnimationClocks = 23;
    inline constexpr std::uint32_t FloatItemCondition = 24;
    inline constexpr std::uint32_t KnockedState = 25;
    inline constexpr std::uint32_t ProcessAction = 26;
    inline constexpr std::uint32_t CombatRandomState = 27;
    inline constexpr std::uint32_t MeleeIntent = 28;
    inline constexpr std::uint32_t DrawState = 29;
    inline constexpr std::uint32_t ActorKnockback = 30;
    inline constexpr std::uint32_t ActorRagdolls = 31;
    inline constexpr std::uint32_t PackedVelocity = 32;
    inline constexpr std::uint32_t RagdollMotion = 33;
    inline constexpr std::uint32_t BlendSnapshots = 34;
    inline constexpr std::uint32_t RagdollControllers = 35;
    inline constexpr std::uint32_t BlendTimeCache = 36;
    inline constexpr std::uint32_t PlayerBowTimer = 37;
    inline constexpr std::uint32_t BowPlayback = 38;
    inline constexpr std::uint32_t BowHoldLatch = 39;
    inline constexpr std::uint32_t PlacedItemState = 40;
    inline constexpr std::uint32_t OwnershipExtras = 41;
    inline constexpr std::uint32_t CrimeContracts = 42;
    // Version 43 widened bounty deltas. Only version 42 uses the integer encoding.
    inline constexpr std::uint32_t Bounty = 44;
    inline constexpr std::uint32_t SharedBountyValidation = 45;
    inline constexpr std::uint32_t Reputation = 46;
    inline constexpr std::uint32_t DropRelations = 47;
    inline constexpr std::uint32_t InventoryScale = 48;
    inline constexpr std::uint32_t PowerAttackPhase = 49;
    inline constexpr std::uint32_t WorldRegistration = 50;
    inline constexpr std::uint32_t BlendRegistration = 51;
    inline constexpr std::uint32_t InternalFilters = 52;
    inline constexpr std::uint32_t LooseWeapons = 53;
    inline constexpr std::uint32_t MeleeReactions = 54;
    inline constexpr std::uint32_t SequenceRetirement = 55;
    inline constexpr std::uint32_t ReactionPose = 56;
    inline constexpr std::uint32_t FirstPersonMelee = 57;
    inline constexpr std::uint32_t StrikePoses = 58;
    inline constexpr std::uint32_t PassiveSequences = 59;
    inline constexpr std::uint32_t CounterAttacks = 60;
    inline constexpr std::uint32_t HeldBlocks = 61;
    inline constexpr std::uint32_t ActorMovement = 62;
    inline constexpr std::uint32_t AdjustedPosition = 63;
    inline constexpr std::uint32_t SpokenDialogue = 64;
    inline constexpr std::uint32_t IgnoreFriendlyHits = 65;
    inline constexpr std::uint32_t DispositionModifiers = 66;
    inline constexpr std::uint32_t FriendHitCounters = 67;
    inline constexpr std::uint32_t CombatControllers = 68;
    inline constexpr std::uint32_t PlayerCombatController = 69;
    inline constexpr std::uint32_t MeleeParalysis = 70;
    inline constexpr std::uint32_t GetUpIdles = 71;
    inline constexpr std::uint32_t GetUpPlayback = 72;
    inline constexpr std::uint32_t GetUpSelections = 73;
    inline constexpr std::uint32_t PendingGetUpRequests = 74;
    inline constexpr std::uint32_t PhysicalHit = 75;
    inline constexpr std::uint32_t MeleeReleaseLatch = 76;
    inline constexpr std::uint32_t Dodge = 77;
    inline constexpr std::uint32_t PassiveSpellType = 78;
    inline constexpr std::uint32_t LeveledContactSpells = 79;
    inline constexpr std::uint32_t CharacterGenerationHistory = 80;
    inline constexpr std::uint32_t FactionReactions = 81;
    inline constexpr std::uint32_t AlertState = 82;
    inline constexpr std::uint32_t BoundEquipment = 83;
    inline constexpr std::uint32_t EssentialOverrides = 84;
    inline constexpr std::uint32_t AnimatedReferences = 85;
    inline constexpr std::uint32_t TrapContacts = 86;
    inline constexpr std::uint32_t SpellCasts = 87;
    inline constexpr std::uint32_t MagicProjectiles = 88;
    inline constexpr std::uint32_t DailyPackageHistory = 89;
    inline constexpr std::uint32_t FactionOverrides = 90;
    inline constexpr std::uint32_t PackageWaiting = 91;
    inline constexpr std::uint32_t IngredientRestoration = 92;
    inline constexpr std::uint32_t ScrollChameleon = 93;
    inline constexpr std::uint32_t PotionAttributes = 94;
    inline constexpr std::uint32_t UsedPowers = 95;
    inline constexpr std::uint32_t ArrowProjectiles = 96;
    inline constexpr std::uint32_t InventoryScripts = 97;
    inline constexpr std::uint32_t IngredientPotency = 98;
    inline constexpr std::uint32_t PotionLight = 99;
    inline constexpr std::uint32_t IngredientTarget = 100;
    inline constexpr std::uint32_t SkillBookHistory = 101;
    inline constexpr std::uint32_t IngredientEndurance = 102;
    inline constexpr std::uint32_t ExtraWeaponBodies = 103;
    inline constexpr std::uint32_t WeaponPoison = 104;
    inline constexpr std::uint32_t TimedWeaponPoison = 105;
    inline constexpr std::uint32_t PlayerFurniture = 106;
    inline constexpr std::uint32_t QuestJournal = 107;
    inline constexpr std::uint32_t ActorNameAndLevel = 108;
    inline constexpr std::uint32_t NegativeInventoryCounts = 109;
    inline constexpr std::uint32_t QuestBookFlags = 110;
    inline constexpr std::uint32_t BoundAbilityDuration = 111;
    inline constexpr std::uint32_t PackageEventKind = 112;
    inline constexpr std::uint32_t FireWeakness = 113;
    inline constexpr std::uint32_t ScriptedAbilities = 114;
    inline constexpr std::uint32_t EnchantedArrows = 115;
    inline constexpr std::uint32_t CellPublicFlags = 116;
    inline constexpr std::uint32_t MeleeEnchantments = 117;
    inline constexpr std::uint32_t PlayerSpellOverrides = 118;
    inline constexpr std::uint32_t SpellChameleon = 119;
    inline constexpr std::uint32_t Buoyancy = 120;
    inline constexpr std::uint32_t FrostShell = 121;
    inline constexpr std::uint32_t QuestCompletion = 122;
    inline constexpr std::uint32_t PlayerFactionFlags = 123;
    inline constexpr std::uint32_t FortifyEffects = 124;
    inline constexpr std::uint32_t PoisonedArrows = 125;
    inline constexpr std::uint32_t TimedScriptEffects = 126;
    inline constexpr std::uint32_t CellOwners = 127;
    inline constexpr std::uint32_t InteriorResets = 128;
    inline constexpr std::uint32_t CombatStyleOverrides = 129;
    inline constexpr std::uint32_t ClassOverrides = 131;
    inline constexpr std::uint32_t ProjectileTargets = 132;
    inline constexpr std::uint32_t TimedEffectCaster = 132;
    inline constexpr std::uint32_t ScrollChameleonDuration = 132;
    inline constexpr std::uint32_t PlayerAppearance = 133;
    inline constexpr std::uint32_t TimedMagic = 134;
    inline constexpr std::uint32_t CapturedSouls = 135;
    inline constexpr std::uint32_t OutstandingBounty = 136;
    inline constexpr std::uint32_t ItemValues = 137;
    inline constexpr std::uint32_t HiddenQuestItems = 138;
    inline constexpr std::uint32_t CellDisplayNames = 139;

    // Bound equipment predates script owners. Its original displaced items used
    // the inventory layout immediately before bound sources were introduced.
    constexpr std::uint32_t displacedInventory(std::uint32_t version)
    {
        return version >= InventoryScripts ? version : BoundEquipment - 1;
    }
}
