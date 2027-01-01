#include <set>

#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/state/saveversion.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../world/oblivionmaptravel.hpp"
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <components/esm4/loadhair.hpp>
#include <components/esm4/loadeyes.hpp>
#include <games/oblivion/scripts/luarules.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/packagedoor.hpp>
#include <games/oblivion/classes/esm4interactive.hpp>
#include <games/oblivion/classes/oblivionnpc.hpp>
#include <games/oblivion/classes/oblivionlight.hpp>
#include <games/oblivion/scene/oblivionragdoll.hpp>
#include <components/esm4/loadglob.hpp>
#include "preparedworldservices.hpp"
#include <games/oblivion/state/restorebindings.hpp>
#include <games/oblivion/scene/oblivionanimatedreference.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/scene/obliviondooranimation.hpp>
#include <games/oblivion/mechanics/oblivioncharactergen.hpp>
#include <games/oblivion/world/oblivionweapondrop.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <apps/openmw/mwworld/savedreference.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/customdata.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <components/resource/resourcesystem.hpp>

namespace MWWorld
{
    namespace
    {
        bool onlyPendingDoorLock(const ESM4::RuntimeReferenceState& reference, const ESMStore& store,
            const ESM::FormKeyResolver& resolver)
        {
            constexpr auto pending = "native.package.lock_projection_pending";
            if (!reference.mCustomState.contains(pending))
                return false;
            const auto* door = store.search<ESM4::Reference>(reference.mKey);
            const auto locked = reference.mCustomState.find("locked");
            if (!door || door->mDoor.destDoor.isZeroOrUnset() || store.find(door->mBaseObj) != ESM::REC_DOOR4
                || locked == reference.mCustomState.end() || !std::holds_alternative<bool>(locked->second))
                return false;
            const auto* cell = store.get<ESM4::Cell>().search(door->mParent);
            if (!cell && !door->mParentKey.isNull())
                cell = store.search<ESM4::Cell>(door->mParentKey);
            if (!cell)
                return false;
            auto placement = MWMechanics::packageDoorPlacement(*door, cell->mFormKey, resolver);
            placement.mLockLevel = reference.mLockLevel;
            placement.mCustomState["locked"] = locked->second;
            placement.mCustomState[pending] = true;
            if (reference.mCustomState.contains(MWMechanics::OblivionAiService::DoorAccessKey))
                placement.mCustomState[MWMechanics::OblivionAiService::DoorAccessKey] = true;
            return reference == placement;
        }
    }

    void World::validateNativeDropRelations(const ESM4::RuntimeState& state, const ESMStore& store,
        const ESM::FormKeyResolver& resolver, const ESMStore* incoming)
    {
        if (std::none_of(state.mReferences.begin(), state.mReferences.end(),
                [](const auto& reference) { return !reference.mDropRelations.empty(); })) return;
        std::map<ESM::FormKey, ESM::FormKey> relationBases;
        for (const auto& reference : state.mReferences) relationBases.emplace(reference.mKey, reference.mBase);
        const auto relationBase = [&](const ESM::FormKey& key) -> ESM::FormKey {
            if (const auto saved = relationBases.find(key); saved != relationBases.end()) return saved->second;
            if (const auto* npc = store.get<ESM4::ActorCharacter>().search(key)) return npc->mBaseKey;
            if (const auto* creature = store.get<ESM4::ActorCreature>().search(key)) return creature->mBaseKey;
            if (const auto* object = store.get<ESM4::Reference>().search(key)) return object->mBaseKey;
            throw std::invalid_argument("Native drop relation target is missing: " + key.serialize());
        };
        const auto relationActor = [&](const ESM::FormKey& base) {
            return store.get<ESM4::Npc>().search(base) || store.get<ESM4::Creature>().search(base)
                || (incoming && (incoming->get<ESM4::Npc>().search(base)
                    || incoming->get<ESM4::Creature>().search(base)));
        };
        const auto relationItem = [&](const ESM::FormKey& base) {
            const auto id = resolver.toFormId(base);
            return id && (OblivionProfileServices::itemDefinition(store, ESM::RefId(*id))
                || (incoming && OblivionProfileServices::itemDefinition(*incoming, ESM::RefId(*id))));
        };
        const auto relationActorTarget = [&](const ESM::FormKey& key) {
            if (key == state.mPlayer.mReference) return true;
            if (key.isContent() && !store.get<ESM4::ActorCharacter>().search(key)
                && !store.get<ESM4::ActorCreature>().search(key)
                && !oblivionLevelledActorContains(store, key, relationBase(key))) return false;
            return relationActor(relationBase(key));
        };
        const auto relationItemTarget = [&](const ESM::FormKey& key) {
            if (key.isContent() && !store.get<ESM4::Reference>().search(key)) return false;
            return relationItem(relationBase(key));
        };
        for (const auto& reference : state.mReferences)
        {
            const auto& relations = reference.mDropRelations;
            if (relations.mDropper && (!relationItem(reference.mBase)
                || !relationActorTarget(*relations.mDropper)))
                throw std::invalid_argument("Native dropper relation requires a takeable item and actor");
            if (relations.mItems)
            {
                const auto playerValues = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& values) { return values.mActor == state.mPlayer.mReference; });
                const bool player = reference.mKey == state.mPlayer.mReference
                    && playerValues != state.mNativeActorValues.end() && reference.mBase == playerValues->mBase;
                if (!player && !relationActor(reference.mBase))
                    throw std::invalid_argument("Native dropped-list extra requires an actor reference");
                for (const auto& item : *relations.mItems)
                    if (!relationItemTarget(item))
                        throw std::invalid_argument("Native dropped-list entry requires a takeable reference");
            }
        }

    }

    void World::Game::applyRuntimeState(World& gameWorld)
    {
        gameWorld.mSharedDefinitionsPrepared = false;
        if (!gameWorld.runtimeStorage()->mSnapshots.mPending)
        {
            if (gameWorld.runtimeStorage()->mSnapshots.mActive)
                return; // An accepted snapshot must never be replayed by a second apply.
            // A legacy save may omit T4ST, but cannot then declare owners in
            // the native Lua companion. Do not silently orphan those scripts.
            Oblivion::validateScriptOwners({});
            return;
        }
        MWWorld::Game::normalizeEnableParents(gameWorld, *gameWorld.runtimeStorage()->mSnapshots.mPending);
        discardDisabledNativeCombatTargets(*gameWorld.runtimeStorage()->mSnapshots.mPending);
        const ESM4::RuntimeState& state = *gameWorld.runtimeStorage()->mSnapshots.mPending;
        // A live loose model/body is replaced through scene readmission. Reject
        // direct application before changing references or any native authority.
        if (gameWorld.mPhysics)
            for (const auto& owner : gameWorld.mPhysics->looseObjectOwners())
                if (gameWorld.mPhysics->captureLooseObjectSceneBinding(owner))
                    throw std::runtime_error("native loose weapon restore requires scene readmission");
        MWWorld::Game::validateLooseWeaponState(gameWorld, state);
        MWWorld::Game::validateAnimatedReferenceState(gameWorld, state);
        validateNativeDropRelations(state, gameWorld.mStore, ESM::FormKeyResolver(gameWorld.mContentFiles));
        for (const auto& reference : state.mReferences)
            if (const auto marker = reference.mCustomState.find("obscript.dead");
                marker != reference.mCustomState.end() && !std::holds_alternative<bool>(marker->second))
                throw std::invalid_argument("invalid legacy native death marker");
        // This namespace is allocated exclusively by the native World. A
        // restored high-water mark must not reuse a live or deleted identity.
        for (const auto& reference : state.mReferences)
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference"
                && reference.mKey.mValue >= state.mNextDynamicSerial)
                throw std::invalid_argument("native reference serial would reuse a saved identity");
        if (!gameWorld.mPlayer || gameWorld.getPlayerPtr().isEmpty())
            throw std::runtime_error("TES4 runtime-state apply requires ready Player data");
        // Native actor bindings and service allocation must fail before any
        // globals, inventories, serials or projected player stats are changed.
        Oblivion::validateScriptOwners(state);
        std::optional<MWMechanics::OblivionCombatService> preparedCombat;
        std::optional<OblivionScriptManager::PreparedRestore> preparedScripts;
        std::optional<MWMechanics::OblivionAiService::PreparedRestore> preparedAi;
        auto retained = std::move(gameWorld.mRuntime->mStorage->mSnapshots.mPrepared);
        auto preparedFurnitureResources = retained ? retained->mFurnitureResources : MWWorld::Game::prepareFurnitureState(gameWorld, state);
        auto preparedGetUpResources = retained && retained->mGetUpResources ? retained->mGetUpResources
            : MWWorld::Game::prepareGetUpResources(gameWorld, state);
        auto preparedAnimatedReferences = retained && retained->mAnimatedReferences ? retained->mAnimatedReferences
            : std::make_shared<const NativeAnimatedReferenceStates>(state.mNativeAnimatedReferences);
        auto preparedLooseWeapons = retained && retained->mLooseWeapons ? retained->mLooseWeapons
            : std::make_shared<const NativeLooseWeaponStates>(state.mNativeLooseWeapons);
        if (retained)
        {
            // Admission prepared these allocations against immutable content.
            // Consume them only now; pending state was never a live authority.
            preparedCombat = std::move(retained->mCombat);
            preparedScripts = std::move(retained->mScripts);
            preparedAi = std::move(retained->mAi);
        }
        else
        {
            // Direct record readers and retries after a later preparation
            // failure still use the synchronous detached preparation path.
            if (MWMechanics::combatService(gameWorld))
            {
                preparedCombat.emplace();
                preparedCombat->restore(state, gameWorld.mStore);
                preparedCombat->validateRestoredPlayerBinding();
            }
            else
                state.validate();
            if (gameWorld.mRuntime->mStorage->mScriptRuntime)
                preparedScripts.emplace(MWWorld::scriptHost(gameWorld)->prepareRestore(state));
            if (gameWorld.mRuntime->mStorage->mActorPackages)
                preparedAi.emplace(MWMechanics::packageService(gameWorld)->prepareRestore(state));
        }
        const bool nativePlayerValues = preparedCombat
            && preparedCombat->findActorValues(ESM::FormKey::dynamic("player", 1));
        static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility", "speed",
            "endurance", "personality", "luck" };
        static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt", "handtohand",
            "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
            "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
            "speechcraft" };
        const auto validateFloatInput = [](double value, std::string_view name) {
            if (!std::isfinite(value) || value < -std::numeric_limits<float>::max()
                || value > std::numeric_limits<float>::max())
                throw std::runtime_error("TES4 runtime-state " + std::string(name)
                    + " exceeds the finite float domain");
        };
        validateFloatInput(state.mClock.mTimeScale, "time scale");
        const auto validatePlayerFloat = [&](std::string_view name) {
            const auto found = state.mPlayer.mActorValues.find(std::string(name));
            if (found != state.mPlayer.mActorValues.end())
                validateFloatInput(found->second, name);
        };
        validatePlayerFloat("breath_time.current");
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
        {
            const double integral = std::trunc(level->second);
            if (integral < std::numeric_limits<int>::min() || integral > std::numeric_limits<int>::max())
                throw std::runtime_error("TES4 runtime-state level exceeds the integer conversion domain");
        }
        if (!nativePlayerValues)
        {
            for (const auto* name : {"health", "magicka", "fatigue"})
            {
                const std::string prefix(name);
                validatePlayerFloat(prefix + ".base");
                validatePlayerFloat(prefix + ".current");
                if (state.mPlayer.mActorValues.contains(prefix + ".modifier"))
                    validatePlayerFloat(prefix + ".modifier");
                else
                    validatePlayerFloat(prefix + ".modified");
            }
            const auto validateBaseAndModifier = [&](const auto& names) {
                for (const auto* name : names)
                {
                    const std::string prefix(name);
                    validatePlayerFloat(prefix + ".base");
                    validatePlayerFloat(prefix + ".modifier");
                }
            };
            validateBaseAndModifier(attributeNames);
            validateBaseAndModifier(skillNames);
        }
        std::optional<std::array<MWMechanics::DynamicStat<float>, 3>> preparedLegacyResources;
        if (!nativePlayerValues)
        {
            const auto prepareDynamicStat = [&](std::string_view name,
                                                const MWMechanics::DynamicStat<float>& current) {
                const std::string prefix(name);
                const auto value = [&](std::string_view suffix, double fallback) {
                    const auto found = state.mPlayer.mActorValues.find(prefix + std::string(suffix));
                    const double selected = found != state.mPlayer.mActorValues.end() ? found->second : fallback;
                    validateFloatInput(selected, prefix + std::string(suffix));
                    return static_cast<float>(selected);
                };
                const float base = value(".base", current.getBase());
                float modifier = value(".modifier", current.getModifier());
                if (!state.mPlayer.mActorValues.contains(prefix + ".modifier"))
                {
                    const auto oldModified = state.mPlayer.mActorValues.find(prefix + ".modified");
                    if (oldModified != state.mPlayer.mActorValues.end())
                        modifier = static_cast<float>(oldModified->second) - base;
                }
                validateFloatInput(modifier, prefix + " computed modifier");
                MWMechanics::DynamicStat<float> result(base, modifier, value(".current", current.getCurrent()));
                validateFloatInput(result.getModified(false), prefix + " computed maximum");
                return result;
            };
            const auto player = gameWorld.getPlayerPtr();
            const auto& current = player.getClass().getCreatureStats(player);
            // Legacy snapshots have no authority that can own an existing
            // native projection. Normal load reconstructs plain Player data;
            // reject an in-place downgrade before publishing any World state.
            if (current.getHealth().isNativeProjection() || current.getMagicka().isNativeProjection()
                || current.getFatigue().isNativeProjection())
                throw std::invalid_argument("legacy native restore requires reconstructed Player data");
            preparedLegacyResources.emplace(std::array{
                prepareDynamicStat("health", current.getHealth()), prepareDynamicStat("magicka", current.getMagicka()),
                prepareDynamicStat("fatigue", current.getFatigue())});
        }
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        auto preparedCharacterGeneration = state.mPlayer.mCharacterGeneration;
        auto preparedAppearance = state.mPlayer.mAppearance;
        if (preparedAppearance)
        {
            const auto& hair = preparedAppearance->mHair;
            const auto& eyes = preparedAppearance->mEyes;
            if ((!hair.isNull() && !gameWorld.mStore.search<ESM4::Hair>(hair))
                || (!eyes.isNull() && !gameWorld.mStore.search<ESM4::Eyes>(eyes)))
                throw std::runtime_error("TES4 player appearance refers to missing hair or eyes");
        }
        if (preparedCharacterGeneration && !preparedCharacterGeneration->mRecommendedClass.isNull()
            && !gameWorld.mStore.search<ESM4::Class>(preparedCharacterGeneration->mRecommendedClass))
            throw std::runtime_error("native chargen recommendation has no winning CLAS definition");
        std::optional<ESMStore::PreparedPlayerRecord> preparedPlayerRecord;
        ESM::RefId preparedBirthSign = retained ? retained->mPlayerBirthSign : ESM::RefId{};
        if (state.mVersion >= ESM4::SaveVersion::PlayerMetadata && (!retained || !retained->mPlayerMetadataPrepared))
        {
            const auto race = resolver.toFormId(state.mPlayer.mRace);
            const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
            ESM::NPC candidate = *gameWorld.mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
            if (!characterClass && !state.mPlayer.mClass.isDynamic())
                throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
            const ESM::RefId classId = characterClass ? ESM::RefId(*characterClass) : candidate.mClass;
            if (!race || !gameWorld.mStore.get<ESM::Race>().search(ESM::RefId(*race))
                || !gameWorld.mStore.get<ESM::Class>().search(classId))
                throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
            if (!state.mPlayer.mBirthSign.isNull())
            {
                const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                if (!sign || !gameWorld.mStore.get<ESM::BirthSign>().search(ESM::RefId(*sign)))
                    throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
                preparedBirthSign = ESM::RefId(*sign);
            }
            candidate.mName = state.mPlayer.mName;
            candidate.mRace = ESM::RefId(*race);
            candidate.mClass = classId;
            candidate.setIsMale(!state.mPlayer.mFemale);
            preparedPlayerRecord.emplace(gameWorld.mStore.preparePlayerRecord(candidate));
        }
        const std::optional<ESM::FormId> playerCellId = resolver.toFormId(state.mPlayer.mCell);
        if (!playerCellId || !playerCellId->hasContentFile())
            throw std::runtime_error("TES4 runtime-state player cell cannot be resolved");
        CellStore& playerCell = gameWorld.mWorldModel.getCell(ESM::RefId(*playerCellId));
        std::set<ESM::FormKey> deferredDoors;
        // Resolve all target cells before indexing references so moved actors
        // remain independent of record order. Cell caches may load during preflight.
        for (const auto& reference : state.mReferences)
        {
            const auto cellId = resolver.toFormId(reference.mCell);
            if (!cellId || !cellId->hasContentFile())
                throw std::runtime_error("TES4 runtime-state reference cell cannot be resolved: "
                    + reference.mCell.serialize());
            // Do not populate an unvisited cell (and future saves) with
            // every placement just to apply one scheduled lock. A door
            // loaded for another reason still gets a full binding below.
            if (preparedAi && onlyPendingDoorLock(reference, gameWorld.mStore, resolver))
                deferredDoors.insert(reference.mKey);
            else
                gameWorld.mWorldModel.getCell(ESM::RefId(*cellId));
        }
        std::map<ESM::FormKey, Ptr> references;
        gameWorld.mWorldModel.forEachLoadedCellStore([&](CellStore& cell) {
            cell.forEach(
                [&](const Ptr& ptr) {
                    const auto key = ptr.getCellRef().getFormKey();
                    if (!key.isNull())
                    {
                        const auto [owner, inserted] = references.emplace(key, ptr);
                        if (!inserted && owner->second != ptr)
                            throw std::invalid_argument("TES4 runtime-state has multiple live owners for reference: "
                                + key.serialize());
                    }
                    return true;
                }, true);
        });
        struct PreparedReferenceBinding
        {
            const ESM4::RuntimeReferenceState* mState;
            Ptr mReference;
            CellStore* mCell;
            std::optional<ESM::RefId> mOwner;
            std::optional<bool> mLocked;
            std::optional<float> mScale;
            std::optional<ESM::AnimationState> mAnimation;
            std::optional<CellRef> mItemCellRef;
            std::unique_ptr<CustomData> mCustomData;
            bool mReplaceCustomData = false;
        };
        std::optional<CellRef> preparedPlayerDropRelations;
        if (state.mVersion >= ESM4::SaveVersion::DropRelations)
        {
            ESM4::DropRelations relations;
            if (const auto saved = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                    [&](const auto& entry) { return entry.mKey == state.mPlayer.mReference; }); saved != state.mReferences.end())
            {
                if (saved->mDropRelations.mItems)
                {
                    const auto* values = preparedCombat ? preparedCombat->findActorValues(state.mPlayer.mReference) : nullptr;
                    // Older reference envelopes may name the content Player
                    // NPC instead of its independent dynamic actor-value base.
                    const auto* contentBase = gameWorld.mStore.get<ESM4::Npc>().search(saved->mBase);
                    const bool legacy = contentBase && contentBase == &oblivionPlayerBase(gameWorld.mStore);
                    if (!values || (saved->mBase != values->mBase && !legacy))
                        throw std::invalid_argument("Player dropped-list envelope disagrees with native base authority");
                }
                relations = saved->mDropRelations;
            }
            preparedPlayerDropRelations.emplace(gameWorld.getPlayerPtr().getCellRef());
            preparedPlayerDropRelations->setNativeDropRelations(std::move(relations));
        }
        std::vector<PreparedReferenceBinding> preparedReferences;
        std::vector<std::unique_ptr<PreparedSavedNativeReference>> reconstructed;
        preparedReferences.reserve(state.mReferences.size());
        for (const auto& reference : state.mReferences)
        {
            if (reference.mKey == state.mPlayer.mReference) continue;
            const bool levelled = validateOblivionLevelledActor(gameWorld.mStore, reference);
            if (levelled && std::get<bool>(reference.mCustomState.at("native.levelled_actor.empty"))) continue;
            if (isUnresolvedOblivionLevelledPlacement(gameWorld.mStore, reference)) continue;
            auto found = references.find(reference.mKey);
            if (found == references.end() && deferredDoors.contains(reference.mKey))
                continue; // Project the saved lock on first registration.
            if (found == references.end() && (levelled || (reference.mKey.isDynamic()
                && reference.mKey.mNamespace == "native-reference")))
            {
                const auto base = resolver.toFormId(reference.mBase);
                if (!base)
                    throw std::invalid_argument("native saved reference base cannot be resolved");
                const auto cellId = resolver.toFormId(reference.mCell);
                CellStore& cell = gameWorld.mWorldModel.getCell(ESM::RefId(*cellId));
                ESM4::Reference placed{};
                if (levelled) placed = *gameWorld.mStore.get<ESM4::Reference>().search(reference.mKey);
                placed.mFormKey = reference.mKey;
                placed.mParent = ESM::RefId(*cellId);
                placed.mParentKey = reference.mCell;
                placed.mBaseObj = *base;
                placed.mBaseKey = reference.mBase;
                placed.mPos = reference.mPosition;
                reconstructed.push_back(prepareSavedNativeReference(gameWorld.mStore, cell, placed));
                found = references.emplace(reference.mKey, reconstructed.back()->get()).first;
            }
            if (found == references.end())
            {
                if (reference.mKey.isDynamic())
                    continue; // Retain unprojected dynamic state for its future MWClass.
                // ShowMap can reveal a landmark whose CELL has never been visited.
                // The map reads its reveal flags directly from the accepted snapshot.
                if (reference.mCustomState.contains(mapMarkerRevealKey))
                    if (const auto* marker = gameWorld.mStore.search<ESM4::Reference>(reference.mKey);
                        marker && marker->mIsMapMarker && marker->mBaseKey == reference.mBase)
                        continue;
                throw std::runtime_error("TES4 runtime-state reference is not present: " + reference.mKey.serialize());
            }
            const auto baseId = resolver.toFormId(reference.mBase);
            const auto actualBaseId = found->second.getCellRef().getRefId();
            const auto* actualBase = actualBaseId.getIf<ESM::FormId>();
            if (!baseId || actualBase == nullptr || *baseId != *actualBase)
                throw std::runtime_error("TES4 runtime-state reference base mismatch: " + reference.mKey.serialize());
            if (reference.mActorDrawState)
                MWWorld::savedActorDrawState(gameWorld.mStore, found->second, state); // Validate incoming state, not the accepted cache.
            std::optional<CellRef> itemCellRef;
            const auto lightUsage = savedNativeLightUsageTime(gameWorld.mStore, reference);
            std::unique_ptr<CustomData> customData
                = lightUsage ? MWClass::OblivionLight::prepareRemainingUsageTime(*lightUsage) : nullptr;
            const auto& itemClass = found->second.getClass();
            const bool physicalDoor = itemClass.getType() == ESM::REC_DOOR4 && !found->second.getCellRef().getTeleport();
            if (physicalDoor)
            {
                auto motion = savedDoorMotion(gameWorld.mStore, reference);
                if (motion && *motion != DoorState::Idle)
                {
                    auto doorData = std::make_unique<MWClass::ESM4DoorCustomData>();
                    doorData->mDoorState = *motion;
                    customData = std::move(doorData);
                }
            }
            const bool hasItemExtras = reference.mItemCondition || reference.mItemCharge
                || !reference.mWeaponPoison.isNull() || reference.mSoulLevel;
            if (hasItemExtras && !itemClass.isItem(found->second))
                throw std::invalid_argument("TES4 loose item extras require a native takeable reference");
            if (itemClass.isItem(found->second))
            {
                const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, actualBaseId);
                if (!definition || (reference.mItemCondition && definition->mMaxCondition < 0)
                    || (reference.mItemCharge && definition->mMaxCharge < 0.f))
                    throw std::invalid_argument("TES4 loose item extras disagree with the winning item category");
                itemCellRef.emplace(found->second.getCellRef());
                itemCellRef->resetNativeItemCondition();
                if (reference.mItemCondition)
                    itemCellRef->setNativeItemCondition(*reference.mItemCondition);
                itemCellRef->setEnchantmentCharge(reference.mItemCharge.value_or(Oblivion::NoItemCharge));
                OblivionProfileServices::validateWeaponPoison(gameWorld.mStore, actualBaseId, reference.mWeaponPoison);
                itemCellRef->setNativeWeaponPoison(reference.mWeaponPoison);
                OblivionProfileServices::validateCapturedSoul(gameWorld.mStore, actualBaseId, reference.mSoulLevel);
                itemCellRef->setNativeSoulLevel(reference.mSoulLevel);
            }

            if (state.mVersion >= ESM4::SaveVersion::OwnershipExtras)
            {
                if (!itemCellRef) itemCellRef.emplace(found->second.getCellRef());
                const auto global = OblivionProfileServices::resolveOwnershipGlobal(gameWorld.mStore, resolver,
                    reference.mOwnershipGlobal);
                itemCellRef->setNativeOwnershipGlobal(global);
                if (itemCellRef->getNativeReference() || !itemClass.isActor())
                    itemCellRef->setNativeOwnershipRank(reference.mOwnershipRank);
                else if (reference.mOwnershipRank)
                    throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
            }

            if (state.mVersion >= ESM4::SaveVersion::DropRelations)
            {
                if (!itemCellRef) itemCellRef.emplace(found->second.getCellRef());
                itemCellRef->setNativeDropRelations(reference.mDropRelations);
            }

            std::optional<ESM::RefId> owner;
            if (reference.mOwner)
            {
                const auto ownerId = resolver.toFormId(*reference.mOwner);
                if (!ownerId || !ownerId->hasContentFile())
                    throw std::runtime_error("TES4 runtime-state owner cannot be resolved: "
                        + reference.mOwner->serialize());
                owner.emplace(*ownerId);
            }
            std::optional<bool> locked;
            if (const auto saved = reference.mCustomState.find("locked"); saved != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&saved->second);
                if (value == nullptr)
                    throw std::runtime_error(
                        "TES4 runtime-state locked value is not boolean: " + reference.mKey.serialize());
                locked = *value;
            }
            std::optional<float> scale;
            if (const auto saved = reference.mCustomState.find("scale"); saved != reference.mCustomState.end())
                if (const auto* value = std::get_if<double>(&saved->second))
                {
                    validateFloatInput(*value, "reference scale");
                    scale = static_cast<float>(*value);
                }
            std::optional<ESM::AnimationState> animationState;
            const auto animationGroup = reference.mCustomState.find("obscript.animation_group");
            const auto animationProgress = reference.mCustomState.find("obscript.animation_progress");
            const auto animationScripted = reference.mCustomState.find("obscript.animation_scripted");
            bool scriptedAnimation = true;
            if (animationScripted != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&animationScripted->second);
                if (value == nullptr)
                    throw std::runtime_error("TES4 runtime-state animation scripted flag has the wrong type: "
                        + reference.mKey.serialize());
                scriptedAnimation = *value;
            }
            std::optional<double> progress;
            if (animationProgress != reference.mCustomState.end())
            {
                if (const auto* value = std::get_if<double>(&animationProgress->second))
                    progress = *value;
                else
                    throw std::runtime_error(
                        "TES4 runtime-state animation value has the wrong type: " + reference.mKey.serialize());
            }
            else if (const auto playing = reference.mCustomState.find("obscript.animation_playing");
                playing != reference.mCustomState.end())
            {
                // Migration for M7 development saves that recorded the group
                // before animation progress became part of native state.
                if (const auto* value = std::get_if<bool>(&playing->second); value != nullptr && *value)
                    progress = 1.0;
            }
            // Earlier builds missed offscreen activators and animated statics.
            // Recover a failed request only if the model contains the requested group.
            const auto recordedPlaying = reference.mCustomState.find("obscript.animation_playing");
            if (!progress && recordedPlaying != reference.mCustomState.end()
                && std::get_if<bool>(&recordedPlaying->second) && !std::get<bool>(recordedPlaying->second)
                && scriptedAnimation && animationGroup != reference.mCustomState.end()
                && (itemClass.getType() == ESM::REC_ACTI4 || itemClass.getType() == ESM::REC_STAT4))
            {
                if (const auto* group = std::get_if<std::string>(&animationGroup->second))
                    if (auto pending = pendingOblivionSceneryAnimation(found->second, gameWorld.mResourceSystem, *group))
                        animationState.emplace().mScriptedAnims.push_back(std::move(*pending));
            }
            if (animationGroup != reference.mCustomState.end() && progress && scriptedAnimation)
            {
                const auto* group = std::get_if<std::string>(&animationGroup->second);
                if (group == nullptr || group->empty())
                    throw std::runtime_error(
                        "TES4 runtime-state animation group has the wrong type: " + reference.mKey.serialize());
                ESM::AnimationState::ScriptedAnimation animation;
                animation.mGroup = Misc::StringUtils::lowerCase(*group);
                animation.mTime = static_cast<float>(std::clamp(*progress, 0.0, 1.0));
                if (const auto loopCount
                    = reference.mCustomState.find("obscript.animation_loop_count");
                    loopCount != reference.mCustomState.end())
                    if (const auto* value = std::get_if<std::int64_t>(&loopCount->second))
                        animation.mLoopCount = static_cast<std::uint64_t>(std::max<std::int64_t>(0, *value));
                if (const auto absolute = reference.mCustomState.find("obscript.animation_absolute");
                    absolute != reference.mCustomState.end())
                    if (const auto* value = std::get_if<bool>(&absolute->second))
                        animation.mAbsolute = *value;
                animationState.emplace();
                animationState->mScriptedAnims.push_back(std::move(animation));
            }
            const auto cellId = resolver.toFormId(reference.mCell);
            preparedReferences.push_back({&reference, found->second,
                &gameWorld.mWorldModel.getCell(ESM::RefId(*cellId)), owner, locked, scale,
                std::move(animationState), std::move(itemCellRef), std::move(customData),
                physicalDoor || itemClass.getType() == ESM::REC_LIGH4});
        }
        // Construct detached replacement items before changing globals, player
        // identity or live inventories. Content/owner/projection errors must not
        // leave an earlier inventory cleared or only partly reconstructed.
        std::vector<std::pair<Ptr, CellStore*>> cellMoves;
        std::vector<Ptr> relocatedReferences;
        std::set<LiveCellRefBase*> relocatedBases;
        for (auto& binding : preparedReferences)
            if (binding.mReference.getCell() != binding.mCell)
            {
                cellMoves.emplace_back(binding.mReference, binding.mCell);
                binding.mReference = Ptr(binding.mReference.getBase(), binding.mCell);
                relocatedReferences.push_back(binding.mReference);
                relocatedBases.insert(binding.mReference.getBase());
            }
        auto preparedCellMoves = CellStore::prepareMoves(cellMoves);
        auto playerInventory = retained ? std::move(retained->mPlayerInventory)
            : OblivionProfileServices::stageActorInventory(OblivionProfileServices::prepareActorInventory(
                gameWorld.mStore, resolver, state.mPlayer.mInventory));
        if (retained)
        {
            const auto player = gameWorld.getPlayerPtr();
            restoreOblivionScrollSelection(
                gameWorld.mStore, player.getClass().getInventoryStore(player), *playerInventory);
        }
        std::map<ESM::FormKey, std::unique_ptr<InventoryStore>> actorInventories;
        if (retained)
            actorInventories = std::move(retained->mActorInventories);
        else
            for (const auto& reference : state.mReferences)
            {
                const auto base = resolver.toFormId(reference.mBase);
                if (base && (gameWorld.mStore.get<ESM4::Npc>().search(ESM::RefId(*base))
                    || gameWorld.mStore.get<ESM4::Creature>().search(ESM::RefId(*base))))
                {
                    const auto& inventory = reference.mInventory;
                    actorInventories.emplace(reference.mKey, OblivionProfileServices::stageActorInventory(
                        OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, inventory)));
                }
            }
        struct PreparedInventoryBinding
        {
            InventoryStore* mTarget;
            std::unique_ptr<InventoryStore> mContents;
        };
        std::vector<PreparedInventoryBinding> inventories;
        inventories.reserve(preparedReferences.size() + 1);
        std::vector<Ptr> removedItems, insertedItems;
        const auto stageInventory = [&](const Ptr& actor, std::unique_ptr<InventoryStore> contents) {
            auto& target = actor.getClass().getInventoryStore(actor);
            for (auto item = target.begin(); item != target.end(); ++item)
            {
                const Ptr ptr = *item;
                if (ptr.mRef->mWorldModel)
                    removedItems.push_back(ptr);
            }
            for (auto item = contents->begin(); item != contents->end(); ++item)
            {
                Ptr ptr = *item;
                ptr.setContainerStore(&target);
                insertedItems.push_back(ptr);
            }
            inventories.push_back({&target, std::move(contents)});
        };
        stageInventory(gameWorld.getPlayerPtr(), std::move(playerInventory));
        for (const auto& binding : preparedReferences)
            if (binding.mReference.getType() == ESM::REC_NPC_4 || binding.mReference.getType() == ESM::REC_CREA4)
                stageInventory(binding.mReference, std::move(actorInventories.at(binding.mState->mKey)));

        const auto runtimeGlobalName = [](std::string_view nativeName) -> std::string_view {
            if (Misc::StringUtils::ciEqual(nativeName, "GameDaysPassed"))
                return Globals::sDaysPassed.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameDay"))
                return Globals::sDay.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameMonth"))
                return Globals::sMonth.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameYear"))
                return Globals::sYear.getValue();
            return nativeName;
        };
        const auto setVariant = [&validateFloatInput](ESM::Variant& target, const ESM4::RuntimeValue& value) {
            if (target.getType() == ESM::VT_String)
            {
                if (const auto* text = std::get_if<std::string>(&value))
                    target.setString(*text);
                else
                    throw std::runtime_error("TES4 runtime-state string global has a numeric value");
            }
            else if (target.getType() == ESM::VT_Float)
            {
                const double number = std::visit(
                    [](const auto& item) -> double {
                        using T = std::decay_t<decltype(item)>;
                        if constexpr (std::is_same_v<T, std::string>)
                            throw std::runtime_error("TES4 runtime-state numeric global has a string value");
                        else
                            return static_cast<double>(item);
                    },
                    value);
                validateFloatInput(number, "global");
                target.setFloat(static_cast<float>(number));
            }
            else
            {
                const std::int64_t number = std::visit(
                    [](const auto& item) -> std::int64_t {
                        using T = std::decay_t<decltype(item)>;
                        if constexpr (std::is_same_v<T, std::string>)
                            throw std::runtime_error("TES4 runtime-state numeric global has a string value");
                        else if constexpr (std::is_same_v<T, double>)
                        {
                            const double integral = std::trunc(item);
                            // INT64_MAX rounds to the excluded upper bound
                            // when represented as double. Check before casting.
                            if (integral < -0x1p63 || integral >= 0x1p63)
                                throw std::runtime_error("TES4 runtime-state global exceeds the integer conversion domain");
                            return static_cast<std::int64_t>(integral);
                        }
                        else
                            return item;
                    },
                    value);
                target.setInteger(static_cast<std::int32_t>(std::clamp<std::int64_t>(number,
                    std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max())));
            }
        };
        std::vector<std::pair<ESM::Variant*, ESM::Variant>> preparedGlobals;
        preparedGlobals.reserve(state.mGlobals.size());
        for (const auto& [key, value] : state.mGlobals)
        {
            const std::optional<ESM::FormId> formId = resolver.toFormId(key);
            if (!formId || !formId->hasContentFile())
                throw std::runtime_error("TES4 runtime-state global cannot be resolved: " + key.serialize());
            const ESM4::GlobalVariable* global
                = gameWorld.mStore.get<ESM4::GlobalVariable>().search(ESM::RefId(*formId));
            if (global == nullptr || global->mEditorId.empty())
                throw std::runtime_error("TES4 runtime-state global is not present: " + key.serialize());
            auto& target = gameWorld.mGlobalVariables[GlobalVariableName(runtimeGlobalName(global->mEditorId))];
            ESM::Variant prepared = target;
            setVariant(prepared, value);
            preparedGlobals.emplace_back(&target, std::move(prepared));
        }
        std::unique_ptr<MWPhysics::PreparedNativeRagdollSnapshotRestore> preparedPhysics;
        if (gameWorld.mPhysics)
        {
            NativePhysicalBindings bound;
            if (preparedCombat)
                bound = resolveNativePhysicalBindings(
                    *gameWorld.mPhysics, *preparedCombat, state, gameWorld.getPlayerPtr(), gameWorld.mResourceSystem->getVFS());
            else if (!gameWorld.mPhysics->actorRagdollOwners().empty())
                throw std::runtime_error("native physical restore requires combat authority");
            // Bare reference relocation/scale changes cannot migrate an already
            // admitted physical graph. Scene unload/readmission owns that path.
            for (const auto& binding : bound.mBindings)
            {
                if (binding.mPtr == gameWorld.getPlayerPtr())
                {
                    const auto* current = binding.mPtr.get<ESM::NPC>()->mBase;
                    const auto* target = gameWorld.mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
                    const auto race = resolver.toFormId(state.mPlayer.mRace);
                    if (binding.mPtr.getCell() != &playerCell
                        || (state.mVersion >= ESM4::SaveVersion::PlayerMetadata && (!race || ESM::RefId(*race) != current->mRace
                            || current->isMale() == state.mPlayer.mFemale
                            || current->mModel.getNormalized() != target->mModel.getNormalized())))
                        throw std::runtime_error("native physical Player restore requires scene readmission");
                }
                else
                {
                    const auto reference = std::find_if(preparedReferences.begin(), preparedReferences.end(),
                        [&](const auto& item) { return item.mState->mKey == binding.mActor; });
                    if (reference == preparedReferences.end() || reference->mReference != binding.mPtr
                        || reference->mCell != binding.mPtr.getCell() || !reference->mState->mEnabled
                        || reference->mState->mDeleted
                        || (reference->mScale && *reference->mScale != binding.mPtr.getCellRef().getScale()))
                        throw std::runtime_error("native physical actor restore requires scene readmission");
                }
            }
            MWPhysics::NativeRagdollSnapshotGroup physical;
            physical.mTimeCache = state.mNativePhysicalBlendTimeCache;
            for (const auto& binding : bound.mBindings)
                physical.mActors.emplace(binding.mActor, state.mNativeActorRagdolls.at(binding.mActor));
            preparedPhysics = gameWorld.mPhysics->prepareActorRagdollSnapshots(physical, bound.mBindings);
        }
        std::optional<MWMechanics::OblivionCombatService::PreparedRestoredActorState> preparedActorState;
        if (preparedCombat)
        {
            preparedCombat->setPlayerApparelModifiers(state.mPlayer.mInventory, gameWorld.mStore);
            auto residents = gameWorld.mWorldModel.getResidentPtrs();
            std::erase_if(residents, [&](const Ptr& ptr) { return relocatedBases.contains(ptr.mRef); });
            for (const auto& binding : preparedReferences)
                residents.push_back(binding.mReference);
            preparedActorState.emplace(MWMechanics::combatService(gameWorld)->prepareRestoredActorState(
                std::move(*preparedCombat), residents, gameWorld.mPlayer.get()));
        }
        // Prepare one registry replacement after all class/view construction.
        // Incoming item Ptrs already name their final live inventory owner.
        for (const auto& reference : reconstructed)
        {
            if (!reference->isValid())
                throw std::invalid_argument("stale native reference reconstruction");
            insertedItems.push_back(reference->get());
        }
        auto preparedRegistry = gameWorld.mWorldModel.preparePtrReplacement(removedItems, insertedItems, relocatedReferences);
        // Registry preparation assigns IDs to reconstructed references. Their
        // prepared metadata copies must carry those same IDs through the swap.
        for (auto& binding : preparedReferences)
            if (binding.mItemCellRef)
                binding.mItemCellRef->setRefNum(binding.mReference.getCellRef().getRefNum());
        // Character, inventory, registry and native-view preparation completes
        // before any global changes. No acquisition/equipment callbacks run.
        // Preserve FormKey ordering even for editor-ID aliases.
        static_assert(std::is_nothrow_move_assignable_v<ESM::Variant>);
        if (!preparedRegistry.isValid() || !preparedCellMoves.isValid())
            throw std::logic_error("native reference publication preparation is stale");
        if (!preparedCellMoves.commit())
            throw std::logic_error("native cell movement preparation is stale");
        gameWorld.runtimeStorage()->mSnapshots.mActive = std::move(gameWorld.runtimeStorage()->mSnapshots.mPending);
        gameWorld.runtimeStorage()->mSnapshots.resetReferenceQueries();
        gameWorld.mRuntime->mStorage->mReferenceEffects.reset();
        gameWorld.runtimeStorage()->mOblivionLooseWeaponStates = std::move(preparedLooseWeapons);
        gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates = std::move(preparedAnimatedReferences);
        gameWorld.runtimeStorage()->mOblivionIdleResourceCache = preparedGetUpResources ? preparedGetUpResources->mCache : nullptr;
        gameWorld.runtimeStorage()->mOblivionFurnitureResources = std::move(preparedFurnitureResources);
        gameWorld.runtimeStorage()->mOblivionGetUpResources = std::move(preparedGetUpResources);
        gameWorld.runtimeStorage()->mOblivionGetUpLoads.reset();
        preparedRegistry.commit();
        for (auto& reference : reconstructed)
            reference->commit();
        for (auto& inventory : inventories)
            inventory.mTarget->swapPreparedContents(*inventory.mContents);
        gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity.reset();
        gameWorld.runtimeStorage()->mNextOblivionDynamicSerial = state.mNextDynamicSerial;
        for (auto& [target, prepared] : preparedGlobals)
            *target = std::move(prepared);
        gameWorld.mGlobalVariables[Globals::sYear].setInteger(state.mClock.mYear);
        gameWorld.mGlobalVariables[Globals::sMonth].setInteger(state.mClock.mMonth);
        gameWorld.mGlobalVariables[Globals::sDay].setInteger(state.mClock.mDay);
        gameWorld.mGlobalVariables[Globals::sGameHour].setFloat(static_cast<float>(state.mClock.mHour));
        gameWorld.mGlobalVariables[Globals::sTimeScale].setFloat(static_cast<float>(state.mClock.mTimeScale));
        gameWorld.mTimeManager->setup(gameWorld.mGlobalVariables);
        // Typed script globals may intentionally project these floats as integers.
        // Restore the clock owner directly instead of recovering it from that projection.
        gameWorld.mTimeManager->setHour(state.mClock.mHour);
        gameWorld.mTimeManager->updateGlobalFloat(Globals::sTimeScale, static_cast<float>(state.mClock.mTimeScale));
        synchronizeOblivionCalendarGlobals(gameWorld.mGlobalVariables);

        if (preparedPlayerRecord || (retained && retained->mPlayerMetadataPrepared))
        {
            static_assert(std::is_nothrow_copy_assignable_v<ESM::RefId>);
            if (preparedPlayerRecord)
                gameWorld.mPlayer->set(preparedPlayerRecord->commit());
            gameWorld.mPlayer->setBirthSign(preparedBirthSign);
            Oblivion::playerState(*gameWorld.mPlayer).setCharacterGenerationFlags(state.mPlayer.mCharacterGenerationFlags);
        }

        Oblivion::playerState(*gameWorld.mPlayer).swapCharacterGenerationState(preparedCharacterGeneration);
        Oblivion::playerState(*gameWorld.mPlayer).swapAppearance(preparedAppearance);
        gameWorld.mPlayer->setCell(&playerCell);
        const Ptr player = gameWorld.getPlayerPtr();
        player.getRefData().setPosition(state.mPlayer.mPosition);
        MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
        const auto forcedSneak = state.mPlayer.mActorValues.find("obscript.force_sneak");
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceSneak,
            forcedSneak != state.mPlayer.mActorValues.end() && forcedSneak->second != 0.);
        // Native channels are installed by the prepared authority/view commit.
        // Legacy telemetry is not an alternate source for those same values.
        if (!nativePlayerValues)
        {
            stats.setHealth((*preparedLegacyResources)[0]);
            stats.setMagicka((*preparedLegacyResources)[1]);
            stats.setFatigue((*preparedLegacyResources)[2]);
        }
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
            stats.setLevel(static_cast<int>(level->second));
        if (!nativePlayerValues)
        {
            for (std::size_t i = 0; i < attributeNames.size(); ++i)
            {
                MWMechanics::AttributeValue value = stats.getAttribute(ESM::Attribute::indexToRefId(i));
                const std::string prefix(attributeNames[i]);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".base");
                    found != state.mPlayer.mActorValues.end())
                    value.setBase(static_cast<float>(found->second), true);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".modifier");
                    found != state.mPlayer.mActorValues.end())
                    value.setModifier(static_cast<float>(found->second));
                stats.setAttribute(ESM::Attribute::indexToRefId(i), value);
            }
        }
        static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics, ESM::Skill::LongBlade,
            ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand, ESM::Skill::HeavyArmor,
            ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration, ESM::Skill::Destruction,
            ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration, ESM::Skill::Acrobatics,
            ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile, ESM::Skill::Security,
            ESM::Skill::Sneak, ESM::Skill::Speechcraft };
        MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
        if (const auto breath = state.mPlayer.mActorValues.find("breath_time.current");
            breath != state.mPlayer.mActorValues.end())
            npcStats.setTimeToStartDrowning(static_cast<float>(breath->second));
        if (!nativePlayerValues)
        {
            for (std::size_t i = 0; i < skillIds.size(); ++i)
            {
                MWMechanics::SkillValue& value = npcStats.getSkill(ESM::RefId(skillIds[i]));
                const std::string prefix(skillNames[i]);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".base");
                    found != state.mPlayer.mActorValues.end())
                    value.setBase(static_cast<float>(found->second), true);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".modifier");
                    found != state.mPlayer.mActorValues.end())
                    value.setModifier(static_cast<float>(found->second));
            }
        }

        if (preparedPlayerDropRelations
            && !gameWorld.getPlayerPtr().getCellRef().swapNativeDropRelations(*preparedPlayerDropRelations)) std::terminate();
        for (auto& binding : preparedReferences)
        {
            const auto& reference = *binding.mState;
            Ptr ptr = binding.mReference;
            if (binding.mReplaceCustomData)
                ptr.getRefData().setCustomData(std::move(binding.mCustomData));
            if (binding.mItemCellRef)
            {
                static_assert(std::is_nothrow_swappable_v<CellRef>);
                std::swap(ptr.getCellRef(), *binding.mItemCellRef);
            }
            ptr.getRefData().setPosition(reference.mPosition);
            reference.mEnabled ? ptr.getRefData().enable() : ptr.getRefData().disable();
            ptr.getCellRef().setOwner(binding.mOwner.value_or(ESM::RefId()));
            try
            {
                ptr.getCellRef().setLockLevel(reference.mLockLevel);
            }
            catch (const std::logic_error&)
            {
                if (reference.mLockLevel != 0)
                    throw;
            }
            if (binding.mLocked)
                ptr.getCellRef().setLocked(*binding.mLocked);
            if (gameWorld.mRuntime->mStorage->mActorPackages && reference.mCustomState.contains("native.package.lock_projection_pending"))
                MWMechanics::packageService(gameWorld)->applyPendingDoorLockProjection(ptr);
            int count = reference.mDeleted ? 0 : 1;
            if (const auto savedCount = reference.mCustomState.find("count");
                savedCount != reference.mCustomState.end())
            {
                if (const auto* number = std::get_if<std::int64_t>(&savedCount->second))
                    count = static_cast<int>(std::clamp<std::int64_t>(*number,
                        std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
            }
            ptr.getCellRef().setCount(reference.mDeleted ? 0 : count);
            if (binding.mScale)
                ptr.getCellRef().setScale(*binding.mScale);

            if (ptr.getClass().getType() == ESM::REC_NPC_4 || ptr.getClass().getType() == ESM::REC_CREA4)
            {
                MWWorld::Game::restoreActorDrawState(gameWorld, ptr);
                ptr.getClass().getInventoryStore(ptr).setPtr(ptr);
                if (ptr.getClass().getType() == ESM::REC_NPC_4)
                    MWClass::OblivionNpc::refreshNativeEquipment(ptr);
            }
            else if (ptr.getType() == ESM::REC_CONT4)
            {
                // The restored native stock is authoritative on the next access.
                ptr.getRefData().setCustomData(nullptr);
            }

            if (binding.mAnimation)
            {
                static_assert(std::is_nothrow_move_assignable_v<ESM::AnimationState>);
                ptr.getRefData().getAnimationState() = std::move(*binding.mAnimation);
            }
        }
        Log(Debug::Info) << "Applied TES4 runtime state: " << state.mGlobals.size() << " globals, "
                         << state.mReferences.size() << " references, next dynamic serial "
                         << state.mNextDynamicSerial << ", player fatigue=" << stats.getFatigue().getCurrent() << "/"
                         << stats.getFatigue().getBase() << " speed="
                         << stats.getAttribute(ESM::Attribute::Speed).getBase();
        if (preparedScripts)
            preparedScripts->commit();
        if (preparedAi)
            preparedAi->commit();
        if (preparedActorState)
            preparedActorState->commit();
        // All physical data was prepared before World publication. Commit the
        // complete loaded projection and optional shared clock as one group.
        // Retained unowned poses remain in the restored native authority.
        if (preparedPhysics)
            gameWorld.mPhysics->commitActorRagdollSnapshots(*preparedPhysics);
    }
}
