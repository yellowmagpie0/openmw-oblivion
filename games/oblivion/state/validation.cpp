#include <games/oblivion/world/altarcasting.hpp>
#include <components/esm3/loadspel.hpp>
#include <games/oblivion/world/magicaltar.hpp>
#include <games/oblivion/rules/magicsource.hpp>
#include <games/oblivion/rules/dialoguevoices.hpp>
#include <components/esm4/loaddial.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/state/saveversion.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "../world/oblivionmaptravel.hpp"
#include "preparedworldservices.hpp"
#include <games/oblivion/mechanics/oblivionbounditems.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>

#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/savedreference.hpp>
#include <components/esm3/loadbsgn.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrefr.hpp>
#include <games/oblivion/state/playerfencing.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/rules/training.hpp>
#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/rules/vampirism.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/state/placementchanges.hpp>

namespace MWWorld
{
    void World::Game::validateSnapshotContent(const ESM4::RuntimeState& state,
        const std::vector<std::pair<std::string, std::string>>& identities)
    {
        if (state.mVersion < ESM4::SaveVersion::ActorValues)
            throw std::invalid_argument("TES4 saves require native player values (runtime version 9 or newer)");
        state.validate();
        std::vector<ESM4::RuntimeContentIdentity> content;
        content.reserve(identities.size());
        for (const auto& [plugin, fingerprint] : identities)
            content.push_back({ plugin, fingerprint });
        state.validateContent(content);
    }

    void World::Game::discardReplacedReferences(const World& gameWorld, ESM4::RuntimeState& state)
    {
        if (state.mContent.empty())
            return; // An unversioned content set cannot establish what the save saw.

        const ESM4::PlacementChanges changes(gameWorld.mStore.getFormKeyIndex(), state);
        changes.discardDeletedActorAi(state);
        std::erase_if(state.mReferences, [&](const auto& reference) {
            const auto* winner = changes.replacement(reference.mKey);
            if (!winner)
                return false;
            if (winner->mRecordType != ESM4::REC_REFR)
                return changes.deletedActor(*winner, reference.mBase);
            const auto* placed = gameWorld.mStore.get<ESM4::Reference>().searchStatic(reference.mKey);
            if (!winner->mDeleted && (!placed || placed->mBaseKey == reference.mBase))
                return false;

            return changes.matchesSavedPlacement(*winner, reference.mBase);
        });
    }

    void World::Game::validateSaveStateImpl(const World& gameWorld,
        const ESM4::RuntimeState& state, PreparedOblivionServices* prepared, const ESMStore* incoming)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("TES4 runtime state encountered while the Morrowind profile is active");
        MWWorld::Game::validateSnapshotContent(state, gameWorld.runtimeStorage()->mOblivionContentIdentities);
        ESM4::validatePlayerMiscStats(state.mPlayer.mActorValues);
        if (const auto fed = state.mPlayer.mActorValues.find(Oblivion::PendingVampireFeed);
            fed != state.mPlayer.mActorValues.end() && fed->second != 1.0)
            throw std::invalid_argument("Invalid pending vampire feeding");
        ESM4::lessonsTaken(state.mPlayer);
        ESM4::playerAmountSoldStolen(&state);
        if (const auto flag = state.mPlayer.mActorValues.find(std::string(ESM4::PlayerMurdererKey));
            flag != state.mPlayer.mActorValues.end())
            ESM4::playerMurdererValue(flag->second);
        auto furnitureResources = MWWorld::Game::prepareFurnitureState(gameWorld, state);
        if (prepared) prepared->mFurnitureResources = std::move(furnitureResources);
        for (const auto& [spell, known] : state.mPlayerSpellOverrides)
            if (spell.isDynamic())
            {
                const auto* record = customSpell(gameWorld.mStore, spell, incoming);
                if (!record || !ESM4::designQuote(ESM4::AltarKind::Spell, 0, magicDefinitions(gameWorld.mStore),
                        ESM4::readCraftedEffects(record->mEffects), {}))
                    throw std::invalid_argument("Missing or incompatible custom spell: " + spell.serialize());
            }
        for (const auto& [id, projectile] : state.mNativeMagicProjectiles)
            if (projectile.mEffectCode == ESM4::SpellProjectile)
            {
                const auto flight = altarProjectile(gameWorld.mStore, projectile.mSource, incoming);
                if (!flight || flight->mModel != projectile.mModel || !gameWorld.mStore.search<ESM4::Cell>(projectile.mCell))
                    throw std::invalid_argument("Saved player spell projectile no longer resolves");
            }
        MWWorld::Game::validateMagicProjectiles(gameWorld, state);
        MWWorld::Game::validateArrowProjectiles(gameWorld, state, incoming);
        for (const auto& [id, arrow] : state.mNativeArrowProjectiles)
            if (arrow.mPoison.isDynamic() && mixtureEffects(gameWorld.mStore, arrow.mPoison, true, incoming).empty())
                throw std::invalid_argument("Saved crafted arrow poison no longer resolves");
        MWWorld::Game::validateEnvironmentalFire(gameWorld, state);
        validateOblivionIngredientRestoration(gameWorld.mStore, state);
        validateOblivionAwardedSkillBooks(gameWorld.mStore, state);
        for (const auto& [base, flag] : state.mQuestBookFlags)
            if (!hasOblivionQuestItemBase(gameWorld.mStore, base))
                throw std::runtime_error("Quest object override has no supported winning base: " + base.serialize());
        for (const auto& [base, value] : state.mItemValues)
            if (!hasOblivionItemValueBase(gameWorld.mStore, base))
                throw std::runtime_error("Item value override has no supported winning base: " + base.serialize());
        for (const auto& [key, flag] : state.mCellPublicFlags)
        {
            const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
            if (!cell || (cell->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Public flag override has no winning cell: " + key.serialize());
        }
        for (const auto& [key, name] : state.mCellDisplayNames)
        {
            const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
            if (!cell || (cell->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Display name override has no winning cell: " + key.serialize());
        }
        for (const auto& [key, owner] : state.mCellOwners)
        {
            const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
            const auto* npc = gameWorld.mStore.search<ESM4::Npc>(owner);
            const auto* faction = gameWorld.mStore.search<ESM4::Faction>(owner);
            if (!cell || (cell->mFlags & ESM4::Rec_Deleted)
                || ((!npc || (npc->mFlags & ESM4::Rec_Deleted))
                    && (!faction || (faction->mFlags & ESM4::Rec_Deleted))))
                throw std::runtime_error("Cell owner override has an unresolved cell or owner: " + key.serialize());
        }
        for (const auto& key : state.mPendingInteriorResets)
        {
            const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
            if (!cell || cell->isExterior() || (cell->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Pending reset has no winning interior cell: " + key.serialize());
        }
        validateOblivionSelfScrollEffects(gameWorld.mStore, state);
        validateOblivionFortifyEffects(gameWorld.mStore, state);
        validateOblivionPotionAttributes(gameWorld.mStore, state);
        validateOblivionPotionLight(gameWorld.mStore, state);
        std::vector<std::uint32_t> scriptedPowerDurations;
        const auto* scripts = scriptHost(gameWorld);
        for (const auto& instance : state.mScriptInstances)
        {
            if (instance.mContext != state.mPlayer.mReference || !instance.mTimedEffect
                || !instance.mTimedEffect->mCaster.isNull())
                continue;
            const auto* source = gameWorld.mStore.search<ESM4::Spell>(instance.mTimedEffect->mSource);
            if (const auto* effect = source ? resolveOblivionScriptedGreaterPower(*source, scripts) : nullptr)
                scriptedPowerDurations.push_back(effect->mDuration);
        }
        for (const auto& actor : state.mNativeActorValues)
        {
            for (const auto& effect : actor.mTimedMagic)
                validatePlayerMagic(gameWorld.mStore, effect, incoming,
                    actor.mActor == state.mPlayer.mReference ? std::span<const std::uint32_t>(scriptedPowerDurations)
                                                          : std::span<const std::uint32_t>{});
            for (const auto& effect : actor.mWeaponPoisonEffects)
                if (!OblivionProfileServices::isCraftedWeaponPoison(gameWorld.mStore, effect.mPoison, incoming))
                    throw std::invalid_argument("saved crafted poison definition no longer resolves");
        }
        auto getupResources = MWWorld::Game::prepareGetUpResources(gameWorld, state, incoming);
        if (prepared) prepared->mGetUpResources = std::move(getupResources);
        for (const auto& [key, ignored] : state.mIgnoreFriendlyHits)
            if (key.isContent() && !gameWorld.mStore.search<ESM4::ActorCharacter>(key)
                && !gameWorld.mStore.search<ESM4::ActorCreature>(key) && !gameWorld.mStore.search<ESM4::Reference>(key))
                throw std::runtime_error("Friendly-hit flag owner is not a winning placed reference: " + key.serialize());
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        for (const auto& [pair, value] : state.mFactionReactions)
            for (const auto& key : {pair.first, pair.second})
            {
                const auto* faction = gameWorld.mStore.get<ESM4::Faction>().searchStatic(key);
                if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                    throw std::runtime_error("Faction reaction requires a winning FACT: " + key.serialize());
            }
        for (const auto& [key, flags] : state.mPlayerFactionFlags)
        {
            const auto* faction = gameWorld.mStore.search<ESM4::Faction>(key);
            if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Player faction flags require a winning FACT: " + key.serialize());
        }
        validateOblivionBoundEquipment(state, gameWorld.mStore, resolver, incoming);
        validateNativeDropRelations(state, gameWorld.mStore, resolver, incoming);
        MWWorld::Game::validateLooseWeaponState(gameWorld, state);
        if (prepared)
        {
            prepared->mLooseWeapons = std::make_shared<const NativeLooseWeaponStates>(state.mNativeLooseWeapons);
            prepared->mAnimatedReferences = std::make_shared<const NativeAnimatedReferenceStates>(state.mNativeAnimatedReferences);
        }

        const auto validateFloat = [](double value, std::string_view name) {
            if (!std::isfinite(value) || value < -std::numeric_limits<float>::max()
                || value > std::numeric_limits<float>::max())
                throw std::runtime_error("TES4 runtime-state " + std::string(name)
                    + " exceeds the finite float domain");
        };
        validateFloat(state.mClock.mTimeScale, "time scale");
        if (state.mVersion >= ESM4::SaveVersion::PlayerMetadata)
        {
            const auto race = resolver.toFormId(state.mPlayer.mRace);
            const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
            if (!race || !gameWorld.mStore.get<ESM::Race>().search(ESM::RefId(*race))
                || (characterClass && !gameWorld.mStore.get<ESM::Class>().search(ESM::RefId(*characterClass)))
                || (!characterClass && !state.mPlayer.mClass.isDynamic()))
                throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
            // Dynamic class records are supplied by shared save restoration.
            if (!state.mPlayer.mBirthSign.isNull())
            {
                const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                if (!sign || !gameWorld.mStore.get<ESM::BirthSign>().search(ESM::RefId(*sign)))
                    throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
            }
        }
        const auto validateInventory = [&](const auto& items, bool actor, const ESM::FormKey& key) {
            auto refs = OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, items, incoming);
            if (prepared)
            {
                auto contents = OblivionProfileServices::stageActorInventory(refs);
                if (actor)
                    prepared->mActorInventories.emplace(key, std::move(contents));
                else
                    prepared->mPlayerInventory = std::move(contents);
            }
        };
        validateInventory(state.mPlayer.mInventory, false, {});
        const auto validateCell = [&](const ESM::FormKey& key) {
            if (!gameWorld.mStore.get<ESM4::Cell>().search(key))
                throw std::runtime_error("TES4 runtime-state cell is not present: " + key.serialize());
        };
        validateCell(state.mPlayer.mCell);
        if (!state.mNativeCrime.mIncidents.empty() || !state.mNativeCrime.mArrests.empty()
            || !state.mNativeCrime.mJails.empty())
        {
            std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> references;
            for (const auto& reference : state.mReferences) references.emplace(reference.mKey, &reference);
            const auto playerReference = [&](const ESM::FormKey& key) {
                const auto identity = ESM4::runtimeReferenceKey(key);
                return identity == ESM4::runtimeReferenceKey(state.mPlayer.mReference)
                    || identity == ESM::FormKey::dynamic("player", 1);
            };
            const auto actor = [&](const ESM::FormKey& key) {
                const auto identity = ESM4::runtimeReferenceKey(key);
                if (key.isNull() || playerReference(key))
                    return;
                const auto* character = gameWorld.mStore.search<ESM4::ActorCharacter>(identity);
                const auto* creature = gameWorld.mStore.search<ESM4::ActorCreature>(identity);
                const auto validBase = [&](const ESM::FormKey& base, std::optional<bool> expectedCreature) {
                    const auto* npc = gameWorld.mStore.search<ESM4::Npc>(base);
                    const auto* crea = gameWorld.mStore.search<ESM4::Creature>(base);
                    return (npc != nullptr) != (crea != nullptr)
                        && (!expectedCreature || *expectedCreature == (crea != nullptr))
                        && (!npc || (npc->mIsTES4 && npc->mFormKey == base))
                        && (!crea || (crea->mAttackReach && crea->mFormKey == base));
                };
                if (character || creature)
                {
                    const auto* placed = character ? character : creature;
                    if (!(character && creature) && placed->mFormKey == identity
                        && validBase(placed->mBaseKey, creature != nullptr))
                        return;
                }
                else if (const auto found = references.find(identity); found != references.end()
                    && validBase(found->second->mBase, std::nullopt))
                    return;
                throw std::runtime_error("Native crime actor has no winning actor binding: " + key.serialize());
            };
            const auto reference = [&](const ESM::FormKey& key) {
                if (key.isNull() || playerReference(key)) return;
                if (!references.contains(key) && !gameWorld.mStore.get<ESM4::Reference>().search(key)
                    && !gameWorld.mStore.get<ESM4::ActorCharacter>().search(key) && !gameWorld.mStore.get<ESM4::ActorCreature>().search(key))
                    throw std::runtime_error("Native crime reference has no winning binding: " + key.serialize());
            };
            const auto owner = [&](const ESM::FormKey& key) {
                if (key.isNull()) return;
                const auto id = resolver.toFormId(key);
                if (!id || (!gameWorld.mStore.get<ESM4::Npc>().search(ESM::RefId(*id))
                    && !gameWorld.mStore.get<ESM4::Faction>().search(ESM::RefId(*id))))
                    throw std::runtime_error("Native crime owner has no winning NPC/faction: " + key.serialize());
            };
            for (const auto& incident : state.mNativeCrime.mIncidents)
            {
                actor(incident.mRequest.mPerpetrator);
                actor(incident.mRequest.mVictim);
                reference(incident.mRequest.mAffectedReference);
                validateCell(incident.mRequest.mCell);
                owner(incident.mRequest.mOwnership.mOwner);
                OblivionProfileServices::resolveOwnershipGlobal(gameWorld.mStore, resolver, incident.mRequest.mOwnership.mGlobal);
                for (const auto& witness : incident.mOutcome.mWitnesses) actor(witness.mWitness);
                for (const auto& delta : incident.mOutcome.mFactionDeltas)
                    if (!gameWorld.mStore.get<ESM4::Faction>().search(delta.mFaction))
                        throw std::runtime_error("Native crime faction delta has no winning faction");
            }
            for (const auto& arrest : state.mNativeCrime.mArrests)
            {
                actor(arrest.mActor);
                actor(arrest.mAuthority);
                if (!arrest.mDestination.isNull()) validateCell(arrest.mDestination);
            }
            for (const auto& jail : state.mNativeCrime.mJails)
            {
                actor(jail.mActor);
                for (const auto& key : {jail.mPrison, jail.mEvidence, jail.mBelongings, jail.mRelease}) reference(key);
                for (const auto& item : jail.mProperty)
                {
                    // Instance/owner metadata describes original property; an
                    // instance may no longer exist after a committed transfer.
                    ESM4::RuntimeInventoryItem metadata;
                    metadata.mBase = item.mBase;
                    metadata.mCount = item.mCount;
                    metadata.mCondition = item.mCondition.value_or(Oblivion::NoItemCondition);
                    metadata.mCharge = item.mCharge.value_or(Oblivion::NoItemCharge);
                    (void)OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, {metadata}, incoming);
                    owner(item.mOriginalOwner);
                    OblivionProfileServices::resolveOwnershipGlobal(gameWorld.mStore, resolver, item.mOriginalOwnershipGlobal);
                }
            }
        }
        for (const auto& reference : state.mReferences)
        {
            validateCell(reference.mCell);
            MWWorld::Game::validateSpawn(gameWorld, reference);
            const bool levelled = validateOblivionLevelledActor(gameWorld.mStore, reference);
            const bool levelledActor = levelled
                && !std::get<bool>(reference.mCustomState.at("native.levelled_actor.empty"));
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference"
                && reference.mKey.mValue >= state.mNextDynamicSerial)
                throw std::invalid_argument("native reference serial would reuse a saved identity");
            const auto baseId = resolver.toFormId(reference.mBase);
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference")
            {
                if (!baseId)
                    throw std::invalid_argument("native saved reference base cannot be resolved");
                const auto type = savedNativeReferenceType(gameWorld.mStore, ESM::RefId(*baseId));
                if ((type == ESM::REC_NPC_4 || type == ESM::REC_CREA4) && reference.mOwnershipRank)
                    throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
            }
            const bool actor = baseId && (gameWorld.mStore.get<ESM4::Npc>().search(ESM::RefId(*baseId))
                || gameWorld.mStore.get<ESM4::Creature>().search(ESM::RefId(*baseId)));
            if (actor)
                validateInventory(reference.mInventory, true, reference.mKey);
            else
                for (const auto& item : reference.mInventory)
                {
                    // Retained container contents can still be leveled templates.
                    // Their expansion belongs to the shared inventory authority.
                    if (item.mBase.isDynamic())
                        continue; // Requires incoming shared dynamic records.
                    const auto id = resolver.toFormId(item.mBase);
                    if (!id || (!OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id))
                        && !gameWorld.mStore.get<ESM4::LevelledItem>().search(ESM::RefId(*id))))
                        throw std::runtime_error("TES4 retained inventory item has no winning item/list: "
                            + item.mBase.serialize());
                    OblivionProfileServices::resolveOwnershipGlobal(gameWorld.mStore, resolver, item.mOwnershipGlobal);
                }
            OblivionProfileServices::resolveOwnershipGlobal(gameWorld.mStore, resolver, reference.mOwnershipGlobal);
            if (reference.mOwner)
            {
                const auto owner = resolver.toFormId(*reference.mOwner);
                if (!owner || !owner->hasContentFile())
                    throw std::runtime_error("TES4 runtime-state owner cannot be resolved: "
                        + reference.mOwner->serialize());
            }
            for (const auto name : {"obscript.dead", "locked", "obscript.animation_scripted", "obscript.door_default_open",
                     "native.dialogue.talked_to_player", ESM4::PlayerProvokedKey, CaughtPickpocketKey})
                if (const auto value = reference.mCustomState.find(name); value != reference.mCustomState.end()
                    && !std::holds_alternative<bool>(value->second))
                    throw std::invalid_argument("TES4 runtime-state " + std::string(name) + " is not boolean");
            if (reference.mCustomState.contains(CaughtPickpocketKey))
            {
                const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : gameWorld.mStore;
                if (!definitions.search<ESM4::Npc>(reference.mBase))
                    throw std::invalid_argument("Native pickpocket history requires an NPC reference");
            }
            if (const auto it = reference.mCustomState.find(InvestmentGoldKey); it != reference.mCustomState.end())
            {
                const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : gameWorld.mStore;
                const auto* amount = std::get_if<std::int64_t>(&it->second);
                if (!amount || *amount <= 0 || *amount > std::numeric_limits<std::int32_t>::max()
                    || !definitions.search<ESM4::Npc>(reference.mBase))
                    throw std::invalid_argument("Invalid native merchant investment");
            }
            bool dialogueHistory = reference.mCustomState.contains("native.dialogue.talked_to_player");
            for (const auto& [name, value] : reference.mCustomState)
            {
                if (!name.starts_with(ESM4::HeardDialoguePrefix))
                    continue;
                const auto id = std::string_view(name).substr(ESM4::HeardDialoguePrefix.size());
                const auto key = ESM::FormKey::deserialize(id);
                if (key.serialize() != id || !key.isContent() || !std::get_if<bool>(&value) || !std::get<bool>(value)
                    || (!gameWorld.mStore.search<ESM4::Dialogue>(key) && !gameWorld.mStore.search<ESM4::DialogInfo>(key)))
                    throw std::invalid_argument("Invalid native heard dialogue entry");
                dialogueHistory = true;
            }
            if (dialogueHistory)
            {
                const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : gameWorld.mStore;
                if (!definitions.search<ESM4::Npc>(reference.mBase)
                    && !definitions.search<ESM4::Creature>(reference.mBase))
                    throw std::invalid_argument("Native dialogue history requires an actor reference");
            }
            if (const auto scale = reference.mCustomState.find("scale"); scale != reference.mCustomState.end())
                if (const auto* value = std::get_if<double>(&scale->second))
                    validateFloat(*value, "reference scale");
            const auto progress = reference.mCustomState.find("obscript.animation_progress");
            if (progress != reference.mCustomState.end() && !std::holds_alternative<double>(progress->second))
                throw std::runtime_error("TES4 runtime-state animation value has the wrong type: "
                    + reference.mKey.serialize());
            const auto group = reference.mCustomState.find("obscript.animation_group");
            const auto scripted = reference.mCustomState.find("obscript.animation_scripted");
            const auto playing = reference.mCustomState.find("obscript.animation_playing");
            const bool hasProgress = progress != reference.mCustomState.end()
                || (playing != reference.mCustomState.end() && std::get_if<bool>(&playing->second)
                    && std::get<bool>(playing->second));
            if (group != reference.mCustomState.end() && hasProgress
                && (scripted == reference.mCustomState.end() || std::get<bool>(scripted->second)))
            {
                const auto* name = std::get_if<std::string>(&group->second);
                if (!name || name->empty())
                    throw std::runtime_error("TES4 runtime-state animation group has the wrong type: "
                        + reference.mKey.serialize());
            }
            if (!reference.mWeaponPoison.isNull())
            {
                if (!baseId)
                    throw std::invalid_argument("native coating weapon base cannot be resolved");
                OblivionProfileServices::validateWeaponPoison(gameWorld.mStore, ESM::RefId(*baseId), reference.mWeaponPoison, incoming);
            }
            if (reference.mSoulLevel)
            {
                if (!baseId)
                    throw std::invalid_argument("Native soul gem base cannot be resolved");
                OblivionProfileServices::validateCapturedSoul(gameWorld.mStore, ESM::RefId(*baseId), reference.mSoulLevel);
            }
            if (reference.mItemCondition || reference.mItemCharge)
            {
                const auto item = baseId ? OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*baseId))
                                         : std::nullopt;
                if (!item || (reference.mItemCondition && item->mMaxCondition < 0)
                    || (reference.mItemCharge && item->mMaxCharge < 0.f))
                    throw std::invalid_argument("TES4 loose item extras disagree with the winning item category");
            }
            const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : gameWorld.mStore;
            savedNativeLightUsageTime(definitions, reference);
            savedDoorMotion(definitions, reference);
            if (const auto it = reference.mCustomState.find(mapMarkerRevealKey); it != reference.mCustomState.end())
            {
                const auto* marker = gameWorld.mStore.search<ESM4::Reference>(reference.mKey);
                const auto* flags = std::get_if<std::int64_t>(&it->second);
                if (!marker || !marker->mIsMapMarker || !flags || (*flags != 1 && *flags != 3))
                    throw std::invalid_argument("TES4 revealed map marker has invalid reference or flags");
            }
            if (reference.mKey.isDynamic())
                continue; // Dynamic references are reconstructed from shared save records.
            const auto* npc = gameWorld.mStore.get<ESM4::ActorCharacter>().search(reference.mKey);
            const auto* creature = gameWorld.mStore.get<ESM4::ActorCreature>().search(reference.mKey);
            const auto* object = gameWorld.mStore.get<ESM4::Reference>().search(reference.mKey);
            const auto* base = npc ? &npc->mBaseKey : creature ? &creature->mBaseKey
                : object ? &object->mBaseKey : nullptr;
            if (!base)
                throw std::runtime_error("TES4 runtime-state reference is not present: " + reference.mKey.serialize());
            if (*base != reference.mBase && !levelledActor)
                throw std::runtime_error("TES4 runtime-state reference base mismatch: " + reference.mKey.serialize());
            if ((npc && !gameWorld.mStore.get<ESM4::Npc>().search(*base))
                || (creature && !gameWorld.mStore.get<ESM4::Creature>().search(*base)))
                throw std::runtime_error("TES4 runtime-state actor base is not present: " + base->serialize());
            if (reference.mActorDrawState && !npc && !creature && !levelledActor)
                throw std::runtime_error("TES4 runtime-state actor draw state requires an actor reference");
            if (reference.mDropRelations.mItems && !npc && !creature && !levelledActor)
                throw std::invalid_argument("Native dropped-list owner requires ACHR/ACRE");
            if (reference.mDropRelations.mDropper && !object)
                throw std::invalid_argument("Native dropper extra requires REFR");
            if ((npc || creature || levelledActor) && reference.mOwnershipRank)
                throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
        }
        // Exercise the same detached preparations used by restore. Admission
        // retains these plans; validation-only callers discard them. Neither
        // path publishes services, graphs, registry entries or queued events.
        MWMechanics::OblivionCombatService combat;
        combat.restore(state, gameWorld.mStore);
        combat.validateRestoredPlayerBinding();
        const auto validatePlayerFloat = [&](std::string_view name) {
            if (const auto value = state.mPlayer.mActorValues.find(name); value != state.mPlayer.mActorValues.end())
                validateFloat(value->second, name);
        };
        validatePlayerFloat("breath_time.current");
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
            if (std::trunc(level->second) < std::numeric_limits<int>::min()
                || std::trunc(level->second) > std::numeric_limits<int>::max())
                throw std::runtime_error("TES4 runtime-state level exceeds the integer conversion domain");
        if (!combat.findActorValues(ESM::FormKey::dynamic("player", 1)))
        {
            for (const auto name : {"health", "magicka", "fatigue"})
            {
                const std::string prefix(name);
                validatePlayerFloat(prefix + ".base");
                validatePlayerFloat(prefix + ".current");
                validatePlayerFloat(prefix + (state.mPlayer.mActorValues.contains(prefix + ".modifier")
                    ? ".modifier" : ".modified"));
            }
            for (const auto name : {"strength", "intelligence", "willpower", "agility", "speed", "endurance",
                     "personality", "luck", "armorer", "athletics", "blade", "block", "blunt", "handtohand",
                     "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
                     "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
                     "speechcraft"})
                for (const auto suffix : {".base", ".modifier"})
                    validatePlayerFloat(std::string(name) + suffix);
        }
        for (const auto& [key, value] : state.mGlobals)
        {
            const auto id = resolver.toFormId(key);
            if (!id || !gameWorld.mStore.get<ESM4::GlobalVariable>().search(ESM::RefId(*id)))
                throw std::runtime_error("TES4 runtime-state global is not present: " + key.serialize());
            if (std::holds_alternative<std::string>(value))
                throw std::runtime_error("TES4 runtime-state numeric global has a string value");
        }
        if (prepared && MWMechanics::combatService(gameWorld))
            prepared->mCombat.emplace(std::move(combat));
        if (gameWorld.mRuntime->mStorage->mScriptRuntime)
        {
            auto scripts = gameWorld.mRuntime->mStorage->mScriptRuntime->prepareRestore(state);
            if (prepared)
                prepared->mScripts.emplace(std::move(scripts));
        }
        if (gameWorld.mRuntime->mStorage->mActorPackages)
        {
            auto ai = gameWorld.mRuntime->mStorage->mActorPackages->prepareRestore(state, prepared != nullptr);
            if (prepared)
                prepared->mAi.emplace(std::move(ai));
        }
    }
}
