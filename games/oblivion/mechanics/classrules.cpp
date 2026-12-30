#include <games/oblivion/world/magicitems.hpp>
#include <components/esm4/weapontype.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../ui/windows.hpp"
#include <games/oblivion/world/oblivionmaptravel.hpp>
#include "../classes/items.hpp"
#include <games/oblivion/world/playerstate.hpp>
#include <games/oblivion/state/legacydeathmarker.hpp>
#include "classrules.hpp"
#include "../scripts/oblivionscriptmanager.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwclass/actorrules.hpp>
#include "oblivioncombat.hpp"
#include "oblivionmelee.hpp"
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadweap.hpp>
#include <games/oblivion/rules/playermechanics.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>

#include <games/oblivion/state/restorebindings.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/activespells.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace Oblivion
{
    const MWClass::ActorRules& classRules()
    {
        static const MWClass::ActorRules rules{
            .mSavedInventory = [](const MWWorld::World& world, const MWWorld::Ptr& actor) {
                return MWWorld::Game::prepareSavedActorInventory(world, actor);
            },
            .mAfterActorCreated = [](MWWorld::World& world, const MWWorld::Ptr& actor) {
                MWWorld::Game::restoreActorDrawState(world, actor);
                if (auto* combat = MWMechanics::combatService(world))
                    if (const auto* values = combat->findActorValues(actor.getCellRef().getFormKey());
                        values && combat->findActorLife(values->mActor))
                        MWWorld::Game::initializeNonPlayerActor(world, actor, values->mProcess);
            },
            .mRebuild = [](MWBase::World& world, const ESM::NPC& npc, const ESM::RefId& sign,
                            const ESM::Class* custom, MWClass::CharacterChange change) {
                std::uint8_t flags = 0;
                switch (change)
                {
                    case MWClass::CharacterChange::Rebuild: break;
                    case MWClass::CharacterChange::Race: flags = 0x02; break;
                    case MWClass::CharacterChange::Class: flags = 0x04; break;
                    case MWClass::CharacterChange::BirthSign: flags = 0x08; break;
                }
                MWWorld::Game::replacePlayerCharacter(static_cast<MWWorld::World&>(world), npc, sign, custom, flags);
            },
            .mWalkSpeed = &ESM4::playerWalkSpeed,
            .mRunSpeed = &ESM4::playerRunSpeed,
            .mJumpVelocity = [](float skill, float encumbrance, float capacity, float fatigue) {
                return ESM4::playerJumpVelocity(skill, encumbrance, capacity) * std::sqrt(fatigue);
            },
            .mSwimAtLandSpeed = true,
            .mInventoryWeight = [](MWBase::World& world, const MWWorld::Ptr& ptr, float weight) {
                if (ptr.getType() != ESM::REC_NPC_4)
                    return weight;
                return ptr == world.getPlayerPtr() ? MWMechanics::oblivionInventoryWeight(world, ptr)
                                                   : MWMechanics::oblivionNpcEncumbrance(world, ptr);
            },
            .mPlayerEncumbrance = [](MWBase::World& world) {
                return MWWorld::Game::getPlayerEncumbrance(static_cast<MWWorld::World&>(world));
            },
            .mPlayerArmor = &MWMechanics::oblivionArmorRating,
            .mQuestItem = [](MWBase::World& world, const MWWorld::Ptr& item) {
                const auto player = world.getPlayerPtr();
                if (item.getContainerStore() != &player.getClass().getContainerStore(player))
                    return false;
                const auto& store = world.getStore();
                const auto definition = MWWorld::OblivionProfileServices::itemDefinition(
                    store, MWWorld::OblivionProfileServices::nativeItemId(store, item.getCellRef().getRefId()),
                    &static_cast<MWWorld::World&>(world));
                return definition && definition->mQuestItem;
            },
            .mTravel = &MWWorld::partyTravelRules(),
            .mPresentation = &Oblivion::presentationRules(),
            .mItems = &Oblivion::itemRules(),
            .mWaterWalking = [](const MWWorld::Ptr& actor) {
                return actor.getType() == ESM::REC_CREA4 && MWWorld::oblivionCreatureHasWaterWalking(
                    *MWBase::Environment::get().getESMStore(), *actor.get<ESM4::Creature>()->mBase);
            },
            .mKeepOpenDialogue = true,
            .mSeparateMagic = true,
            .mConsume = [](MWBase::World& world, const MWWorld::Ptr& item, const MWWorld::Ptr& actor) {
                if (!item.isEmpty() && item.getClass().getType() == ESM::REC_INGR)
                    return MWWorld::consumeOblivionIngredient(world, item, actor);
                return MWWorld::Game::consumePotion(static_cast<MWWorld::World&>(world), item, actor);
            },
            .mHidePlayerQuestItems = [](const MWBase::World& world) {
                return MWWorld::Game::questItemsHidden(static_cast<const MWWorld::World&>(world));
            },
        };
        return rules;
    }
}

namespace MWWorld
{
    float World::Game::getPlayerInventoryWeight(const World& gameWorld)
    {
        const Ptr player = const_cast<World*>(&gameWorld)->getPlayerPtr();
        return MWMechanics::oblivionInventoryWeight(*const_cast<World*>(&gameWorld), player);
    }

    float World::Game::getPlayerEncumbrance(const World& gameWorld)
    {
        const float weight = MWWorld::Game::getPlayerInventoryWeight(gameWorld);
        const auto* values = MWMechanics::combatService(gameWorld)
            ? MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
        return values && values->mBuoyancy ? std::max(0.f, weight - values->mBuoyancy->mMagnitude) : weight;
    }

    std::optional<ESM4::ActorDrawState> savedActorDrawState(
        const ESMStore& store, const Ptr& actor, const ESM4::RuntimeState& state)
    {
        if (actor.isEmpty())
            return std::nullopt;
        const auto key = actor.getCellRef().getFormKey();
        const auto saved = std::find_if(state.mReferences.begin(),
            state.mReferences.end(), [&](const auto& reference) { return reference.mKey == key; });
        if (saved == state.mReferences.end() || !saved->mActorDrawState)
            return std::nullopt;
        const auto base = nativeActorBase(actor);
        const auto* npc = store.search<ESM4::Npc>(saved->mBase);
        const auto* creature = store.search<ESM4::Creature>(saved->mBase);
        if (base.isNull() || base != saved->mBase || (npc != nullptr) == (creature != nullptr)
            || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
            || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
            throw std::invalid_argument("native actor draw restore has an invalid class/base binding");
        return saved->mActorDrawState;
    }

    std::optional<ESM4::ActorDrawState> World::Game::savedActorDrawState(const World& gameWorld, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld))
            return std::nullopt;
        return MWWorld::savedActorDrawState(gameWorld.mStore, actor, *activeSnapshot(gameWorld));
    }

    bool World::Game::restoreActorDrawState(const World& gameWorld, const Ptr& actor)
    {
        const auto saved = MWWorld::Game::savedActorDrawState(gameWorld, actor);
        if (!saved)
            return false;
        MWMechanics::DrawState draw;
        switch (*saved)
        {
            case ESM4::ActorDrawState::Nothing: draw = MWMechanics::DrawState::Nothing; break;
            case ESM4::ActorDrawState::Weapon: draw = MWMechanics::DrawState::Weapon; break;
            case ESM4::ActorDrawState::Spell: draw = MWMechanics::DrawState::Spell; break;
            default: throw std::invalid_argument("native actor draw restore has an invalid state");
        }
        // Native class constructors call this only after publishing their
        // custom-data cache, so this access cannot recurse into construction.
        actor.getClass().getCreatureStats(actor).setDrawState(draw);
        return true;
    }

    std::unique_ptr<InventoryStore> World::Game::prepareSavedActorInventory(const World& gameWorld, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty())
            return nullptr;
        const auto base = nativeActorBase(actor);
        if (base.isNull())
            return nullptr;
        const auto key = actor.getCellRef().getFormKey();
        const ESM4::RuntimeState* snapshot = activeSnapshot(gameWorld);
        if (pendingSnapshot(gameWorld))
            for (const auto& reference : pendingSnapshot(gameWorld)->mReferences)
                if (reference.mKey == key && reference.mCustomState.contains("native.levelled_actor.level"))
                {
                    snapshot = pendingSnapshot(gameWorld);
                    break;
                }
        if (!snapshot) return nullptr;
        const auto saved = std::find_if(snapshot->mReferences.begin(),
            snapshot->mReferences.end(), [&](const auto& reference) { return reference.mKey == key; });
        if (saved == snapshot->mReferences.end()
            || saved->mCustomState.contains("native.levelled_actor.inventory_pending")
            || saved->mCustomState.contains("native.spawn.inventory_pending"))
            return nullptr;
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(saved->mBase);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(saved->mBase);
        if (base != saved->mBase || (npc != nullptr) == (creature != nullptr)
            || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
            || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
            throw std::invalid_argument("native actor inventory restore has an invalid class/base binding");
        // A non-null empty store is an authoritative saved empty inventory.
        // Validate and stage before the caller publishes its new class cache.
        // This reads existing save data without creating resource/life authority
        // or invoking live add/equip observers during lazy reconstruction.
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto& inventory = saved->mInventory;
        return OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, inventory));
    }

    bool World::Game::initializePlayerActor(World& gameWorld)
    {
        if (!MWMechanics::combatService(gameWorld) || !gameWorld.mPlayer)
            return false;
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (activeSnapshot(gameWorld))
            for (auto& saved : activeSnapshot(gameWorld)->mReferences)
                if (saved.mKey == ESM::FormKey::dynamic("player", 1))
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native Player death marker");
            legacyDead = *dead;
        }
        MWMechanics::combatService(gameWorld)->initializePlayerActor(*gameWorld.mPlayer, gameWorld.mStore, legacyDead);
        if (marker)
            reference->mCustomState.erase(*marker);
        return true;
    }

    bool World::Game::initializeNonPlayerActor(World& gameWorld, const Ptr& actor, ESM4::ActorValueProcess process, bool activate)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        bool scaled;
        ESM::FormKey actorBase;
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto* base = actor.get<ESM4::Npc>()->mBase;
            if (!base || !base->mIsTES4)
                return false;
            actorBase = base->mFormKey;
            scaled = (base->mBaseConfig.tes4.flags & ESM4::Npc::TES4_PCLevelOffset) != 0;
        }
        else if (actor.getType() == ESM::REC_CREA4)
        {
            const auto* base = actor.get<ESM4::Creature>()->mBase;
            if (!base || !base->mAttackReach)
                return false;
            actorBase = base->mFormKey;
            scaled = (base->mBaseConfig.tes4.flags & ESM4::Creature::TES4_PCLevelOffset) != 0;
        }
        else
            return false;
        const auto key = actor.getCellRef().getFormKey();
        std::optional<std::uint16_t> playerLevel;
        const auto* baseOverride = MWMechanics::combatService(gameWorld)->findActorBase(actorBase);
        const bool levelOverride = baseOverride && baseOverride->mLevel;
        if (levelOverride)
            scaled = baseOverride->mLevel->mScaled;
        if (scaled && (levelOverride || !MWMechanics::combatService(gameWorld)->findActorValues(key)))
        {
            const auto player = gameWorld.getPlayerPtr();
            if (player.isEmpty())
                throw std::invalid_argument("native scaled actor construction requires the player");
            const int level = player.getClass().getCreatureStats(player).getLevel();
            if (level < 1 || level > std::numeric_limits<std::uint16_t>::max())
                throw std::invalid_argument("invalid native construction player level");
            playerLevel = static_cast<std::uint16_t>(level);
        }
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (activeSnapshot(gameWorld))
            for (auto& saved : activeSnapshot(gameWorld)->mReferences)
                if (saved.mKey == key)
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native death marker");
            legacyDead = *dead;
        }
        MWMechanics::combatService(gameWorld)->initializeNonPlayerActor(actor, gameWorld.mStore, playerLevel, process, legacyDead, activate, reference);
        const auto savedFlag = [reference](const char* name) {
            if (!reference)
                return false;
            const auto saved = reference->mCustomState.find(name);
            return saved != reference->mCustomState.end() && saved->second == ESM4::RuntimeValue(true);
        };
        auto& stats = actor.getClass().getCreatureStats(actor);
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceRun, savedFlag("obscript.force_run"));
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceSneak, savedFlag("obscript.force_sneak"));
        if (marker)
            reference->mCustomState.erase(*marker);
        MWWorld::Game::updateBoundEquipment(gameWorld, actor);
        return true;
    }

    bool World::Game::replacePlayerCharacter(World& gameWorld, const ESM::NPC& candidate, const ESM::RefId& birthSign,
        const ESM::Class* customClass, std::uint8_t characterGenerationFlags)
    {
        if (!MWMechanics::combatService(gameWorld) || !gameWorld.mPlayer)
            return false;
        if (characterGenerationFlags & ~0x0f)
            throw std::invalid_argument("invalid native Player character-generation flags");
        static_assert(std::is_nothrow_copy_assignable_v<ESM::RefId>);
        auto metadata = gameWorld.mStore.preparePlayerRecord(candidate, customClass);
        const auto& proposed = metadata.player();
        const auto stats = resolveOblivionPlayerCharacterBaseStats(gameWorld.mStore, proposed.mRace, proposed.mClass,
            !proposed.isMale(), proposed.mNpdt.mLevel, metadata.customClass());
        const auto spells = resolveOblivionPlayerSpellInputs(gameWorld.mStore, proposed.mRace, birthSign);
        std::vector<MWMechanics::OblivionPassiveEffectIdentity> removalOrder;
        const auto actor = ESM::FormKey::dynamic("player", 1);
        if (const auto* previous = MWMechanics::combatService(gameWorld)->findActorValues(actor))
        {
            if (!previous->mPassiveAbilities)
                throw std::invalid_argument("unknown native Player passive ownership during character choice");
            removalOrder = resolveOblivionPlayerPassiveRemovalOrder(gameWorld.mStore, *previous->mPassiveAbilities);
        }
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
        const bool essential = (proposed.mFlags & ESM::NPC::Essential) != 0;
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (activeSnapshot(gameWorld))
            for (auto& saved : activeSnapshot(gameWorld)->mReferences)
                if (saved.mKey == actor)
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native Player death marker");
            legacyDead = *dead;
        }
        MWMechanics::combatService(gameWorld)->initializePlayerCharacter(*gameWorld.mPlayer, gameWorld.mStore, stats, spells.mPassiveAbilities,
            removalOrder, settings, essential, recovery, gameWorld.getGodModeState(), legacyDead);
        // All allocating/validating work is finished. Publish metadata before
        // returning to any rendering, scripts, UI or actor-update callbacks.
        gameWorld.mPlayer->set(metadata.commit());
        gameWorld.mPlayer->setBirthSign(birthSign);
        Oblivion::playerState(*gameWorld.mPlayer).markCharacterGeneration(characterGenerationFlags);
        if (marker)
            reference->mCustomState.erase(*marker);
        return true;
    }

    namespace
    {
        bool canDrinkPotion(World& world, const Ptr& actor)
        {
            if (actor != world.getPlayerPtr())
                return true;
            const auto& store = world.getStore();
            const auto* combat = MWMechanics::combatService(world);
            const auto* values = combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
            if (!values)
                return false;
            std::vector<ESM::FormKey> other;
            // Invisibility and Water Breathing may use the shared timer.
            for (const auto& spell : actor.getClass().getCreatureStats(actor).getActiveSpells())
                if (const auto key = store.get<ESM4::Potion>().findFormKey(spell.getSourceSpellId()))
                    for (const auto& effect : spell.getEffects())
                        if ((effect.mFlags & ESM::ActiveEffect::Flag_Applied) && effect.mTimeLeft > 0)
                            other.push_back(*key);
            if (const auto* scripts = scriptHost(world))
                for (const auto& effect : scripts->playerTimedEffects())
                    if (effect.mSource.isContent() && store.search<ESM4::Potion>(effect.mSource))
                        other.push_back(effect.mSource);
            const auto effectCount = [&](const ESM::FormKey& source) -> std::size_t {
                if (source.isContent())
                {
                    if (const auto* potion = store.search<ESM4::Potion>(source))
                        return potion->mEffects.size();
                    return 0;
                }
                return mixtureEffects(store, source, false).size();
            };
            const auto count = ESM4::activePotionCount(
                *values, { Oblivion::playerState(world.getPlayer()).pendingPotions(), other, effectCount });

            constexpr std::array settings{ "iMagicMaxPotionsNovice", "iMagicMaxPotionsApprentice",
                "iMagicMaxPotionsJourneyman", "iMagicMaxPotionsExpert", "iMagicMaxPotionsMaster" };
            const auto rank = ESM4::combatMastery(combat->getPlayerIntegerValue(ESM4::AV::Alchemy),
                resolveOblivionFatigueSettings(store).mMastery);
            const auto key = store.findEsm4FormKey(settings[static_cast<std::size_t>(rank)]);
            const auto* record = key ? store.search<ESM4::GameSetting>(*key) : nullptr;
            const auto* limit = record ? std::get_if<std::int32_t>(&record->mData) : nullptr;
            if (!limit || *limit < 0 || count < static_cast<unsigned>(*limit))
                return true;
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                if (const auto prompt = windows->getGameSettingString("Interface:PotionLimit", {}); !prompt.empty())
                    windows->interactiveMessageBox(prompt, { "#{sOK}" });
            return false;
        }
    }

    bool World::Game::consumePotion(World& gameWorld, const Ptr& item, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || item.isEmpty() || item.getCellRef().getCount() < 1
            || item.getCellRef().getNativeBoundSource()
            || item.getContainerStore() != &actor.getClass().getContainerStore(actor))
            return false;
        const auto* potion = gameWorld.mStore.get<ESM4::Potion>().search(item.getCellRef().getRefId());
        const auto generated = OblivionInventory::sharedKey(item.getCellRef().getRefId());
        const bool crafted = generated && OblivionProfileServices::isCraftedWeaponPoison(gameWorld.mStore, *generated);
        const auto potionKey = potion ? gameWorld.mStore.get<ESM4::Potion>().findFormKey(item.getCellRef().getRefId())
                                      : generated;
        const auto consumed = [&](bool success) {
            if (success && potionKey && actor == gameWorld.getPlayerPtr())
                Oblivion::playerState(gameWorld.getPlayer()).recordPotion(*potionKey);
            return success;
        };
        if (!potion && !crafted)
            return generated && canDrinkPotion(gameWorld, actor)
                && consumed(drinkMixture(gameWorld, item, actor, *generated));
        if (potionKey && !crafted)
            if (const auto* winner = gameWorld.mStore.getFormKeyIndex().winner(*potionKey);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH))
                return false;
        const bool scriptedPoison = potion && scriptHost(gameWorld)
            && scriptHost(gameWorld)->supportsScriptedWeaponPoison(*potion);
        const bool timed = potionKey && !mixtureEffects(gameWorld.mStore, *potionKey, true).empty();
        if (crafted || timed || ESM4::instantWeaponPoisonDamage(*potion) || scriptedPoison)
        {
            if (actor != gameWorld.getPlayerPtr() || (potion && !potion->mScriptId.isZeroOrUnset())
                || !item.getCellRef().getNativeScriptOwner().isNull()) return false;
            const auto& poison = potionKey;
            if (!poison || !ESM4::weaponPoisonIdentity(*poison)) return false;
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            const auto reject = [&](std::string_view label) {
                if (windows)
                    if (const auto prompt = windows->getGameSettingString(label, {}); !prompt.empty())
                        windows->interactiveMessageBox(prompt, { "#{sOK}" });
                return false;
            };
            auto& inventory = actor.getClass().getInventoryStore(actor);
            const auto equipped = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (equipped == inventory.end())
                return reject("Interface:PoisonNoWeapon");
            const Ptr weapon = *equipped;
            const auto nativeId = OblivionProfileServices::nativeItemId(gameWorld.mStore, weapon.getCellRef().getRefId());
            const auto* form = nativeId.getIf<ESM::FormId>();
            const auto* definition = form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (!definition || !windows)
                return false;
            const bool bow = definition->mData.type == ESM4::WeaponType::Bow;
            if (definition->mData.type == ESM4::WeaponType::Staff)
                return reject("Interface:CannotPoisonStaff");
            if (!weapon.getCellRef().getNativeWeaponPoison().isNull())
                return reject("Interface:AlreadyPoisoned");
            if ((!ESM4::WeaponType::melee(definition->mData.type) && !((scriptedPoison || timed) && bow))
                || weapon.getCellRef().getCount() != 1 || weapon.getCellRef().getNativeBoundSource())
                return false;
            auto debit = inventory.prepareItemRemoval(item, 1);
            auto weaponLease = inventory.prepareItemRemoval(weapon, 1);
            if (debit->getCount() != 1 || !debit->isValid() || !weaponLease->isValid()) return false;
            auto coating = *poison;
            // Validate and allocate before the modal callback boundary and final publication.
            auto staged = weapon.getCellRef();
            staged.setNativeWeaponPoison(coating);
            if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
                gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
            const std::weak_ptr<const char> identity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
            const auto* stateOwner = activeSnapshot(gameWorld);
            const auto prefix = windows->getGameSettingString(bow ? "Interface:PoisonBow" : "Interface:PoisonWeapon", {});
            std::string prompt = prefix.empty() ? std::string(item.getClass().getName(item)) + "\n"
                                                : std::string(prefix) + " ";
            prompt += weapon.getClass().getName(weapon);
            prompt += '?';
            const bool named = !windows->getGameSettingString("sYes", {}).empty()
                && !windows->getGameSettingString("sNo", {}).empty();
            windows->interactiveMessageBox(prompt, { named ? "#{sYes}" : "#{sOK}", named ? "#{sNo}" : "#{sCancel}" },
                true, 1);
            const int choice = windows->readPressedButton();
            if (identity.expired() || gameWorld.getPlayerPtr() != actor || activeSnapshot(gameWorld) != stateOwner)
                return true;
            if (choice != 0) return true;
            const auto current = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (current == inventory.end() || *current != weapon
                || !weaponLease->isValid() || !debit->isValid()) return true;
            std::string notice;
            if (const auto used = windows->getGameSettingString("Interface:ItemUsed", {}); !used.empty())
                notice = std::string(item.getClass().getName(item)) + " " + std::string(used) + ".";
            gameWorld.mWorldModel.registerPtr(item);
            // Both changes precede observers, without allocation or callbacks.
            weapon.getCellRef().swapNativeWeaponPoison(coating);
            if (!debit->commit()) std::terminate();
            Log(Debug::Info) << "TES4 weapon poison applied: poison=" << poison->serialize()
                << " weapon=" << weapon.getCellRef().getRefId().toDebugString() << " count=1";
            MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
            debit->notifyConsumed();
            if (!notice.empty() && debit->ownerIsCurrent())
                windows->messageBox(notice);
            return true;
        }
        if (!canDrinkPotion(gameWorld, actor))
            return false;
        if (consumeOblivionPotionAttributes(gameWorld, item, actor)
            || consumeOblivionPotionLight(gameWorld, item, actor, *potion)
            || consumeOblivionSharedPotionEffect(gameWorld, item, actor, *potion))
            return consumed(true);
        auto* scripts = scriptHost(gameWorld);
        if (scripts && scripts->consumeInstantScriptedPotion(item, actor, *potion))
            return consumed(true);
        const bool player = actor == gameWorld.getPlayerPtr();
        auto amounts = resolveOblivionPotionRestoration(gameWorld.mStore, *potion);
        const ESM4::SpellEffect* controller = nullptr;
        if (!amounts && player && scripts && potionKey && gameWorld.getScriptsEnabled()
            && item.getCellRef().getNativeScriptOwner().isNull())
        {
            amounts = scripts->scriptedRestoration(*potion);
            if (amounts)
                controller = &potion->mEffects.back();
        }
        if (!amounts)
            return potionKey && consumed(drinkMixture(gameWorld, item, actor, *potionKey));
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key)) return false;
        auto debit = actor.getClass().getInventoryStore(actor).prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid())
            return false;
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
        MWWorld::Game::adoptActorLife(gameWorld, actor);
        if (!MWMechanics::combatService(gameWorld)->restorePotionResources(actor, player ? gameWorld.mPlayer.get() : nullptr, *amounts,
                resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore)))
            return false;
        adoption.commit();
        gameWorld.mWorldModel.registerPtr(item);
        if (!debit->commit())
            throw std::logic_error("Restoration potion changed during resource publication");
        if (controller)
            scripts->dispatchSelfEffect(*potionKey, *controller);
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return consumed(true);
    }
}
