#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/rules/dialoguevoices.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../world/oblivionmaptravel.hpp"
#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include "../mechanics/oblivionai.hpp"
#include "../scripts/oblivionscriptmanager.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <games/oblivion/scene/oblivionragdoll.hpp>
#include <apps/openmw/mwmechanics/actors.hpp>
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/state/restorebindings.hpp>
#include <components/esm/util.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadglob.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/resource/resourcesystem.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace MWWorld
{
    NativePhysicalBindings resolveNativePhysicalBindings(MWPhysics::PhysicsSystem& physics,
        const MWMechanics::OblivionCombatService& service, const ESM4::RuntimeState& state,
        const Ptr& player, const VFS::Manager* vfs)
    {
        const auto owners = physics.actorRagdollOwners();
        NativePhysicalBindings result;
        auto& models = result.mModels;
        auto& bindings = result.mBindings;
        models.reserve(owners.size());
        bindings.reserve(owners.size());
        for (const auto& actor : owners)
        {
            const auto key = actor == player ? ESM::FormKey::dynamic("player", 1)
                                             : actor.getCellRef().getFormKey();
            const auto cached = state.mNativeActorRagdolls.find(key);
            const auto* values = service.findActorValues(key);
            const auto* life = service.findActorLife(key);
            const auto base = actor == player && values ? values->mBase : nativeActorBase(actor);
            if (cached == state.mNativeActorRagdolls.end() || !values || !life || base.isNull()
                || values->mBase != base || life->mBase != base || cached->second.mBase != base)
                throw std::runtime_error("native physical state has an unbound actor/base/lifecycle owner");
            // Resolve the current class model, rather than laundering a stale
            // cached model label through a physical adapter.
            auto model = actor.getClass().getCorrectedModel(actor);
            if (actor == player && actor.getType() == ESM::REC_NPC_
                && !actor.get<ESM::NPC>()->mBase->mModel.empty())
                model = Misc::ResourceHelpers::correctActorModelPath(
                    Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                    vfs);
            if (model.empty() || model.value() != cached->second.mModel)
                throw std::runtime_error("native physical state model does not match the current actor");
            models.emplace_back(model.value());
            bindings.push_back({actor, key, base, models.back()});
        }
        return result;
    }

    void World::Game::capturePhysicalState(const World& gameWorld, ESM4::RuntimeState& state, const Ptr& player)
    {
        MWWorld::Game::captureLooseWeaponState(gameWorld, state);
        MWWorld::Game::captureAnimatedReferenceState(gameWorld, state);
        if (!gameWorld.mPhysics)
        {
            // A retained save may be inspected without starting a scene/physics
            // subsystem. Its global clock still belongs to the saved authority.
            if (activeSnapshot(gameWorld))
            {
                state.mNativePhysicalBlendTimeCache = activeSnapshot(gameWorld)->mNativePhysicalBlendTimeCache;
                state.mNativeMovement = activeSnapshot(gameWorld)->mNativeMovement;
            }
            return;
        }
        if (!MWMechanics::combatService(gameWorld))
            throw std::logic_error("native physical save requires combat authority");
        auto& movement = state.mNativeMovement.emplace();
        movement.mDiscardMovements = gameWorld.mDiscardMovements;
        const auto* mechanics = dynamic_cast<const MWMechanics::MechanicsManager*>(
            MWBase::Environment::get().getMechanicsManagerOrNull());
        for (auto snapshot : gameWorld.mPhysics->captureActorMovements())
        {
            const auto key = snapshot.mActor == player ? ESM::FormKey::dynamic("player", 1)
                                                       : snapshot.mActor.getCellRef().getFormKey();
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
            const auto base = snapshot.mActor == player && values ? values->mBase : nativeActorBase(snapshot.mActor);
            if (!values || base.isNull() || values->mBase != base)
                throw std::runtime_error("native movement capture has an unbound actor/base owner");
            snapshot.mState.mBase = base;
            if (mechanics)
                snapshot.mState.mPositionAdjusted = mechanics->getActors().positionAdjusted(snapshot.mActor);
            if (!snapshot.mStandingOn.isEmpty())
            {
                const auto& standing = snapshot.mStandingOn.getCellRef();
                snapshot.mState.mStandingOn = snapshot.mStandingOn == player ? ESM::FormKey::dynamic("player", 1)
                    : standing.getFormKey();
                // Compatibility inventory drops are saved by RefNum in the cell.
                // Physics can rediscover this transient contact after loading.
                if (snapshot.mState.mStandingOn.isNull()
                    && (standing.getNativeReference() || standing.getNativeActor() || standing.hasContentFile()
                        || !snapshot.mStandingOn.getClass().isItem(snapshot.mStandingOn)))
                    throw std::runtime_error("native movement capture has an unidentified standing reference: base="
                        + standing.getRefId().toDebugString()
                        + " type=" + std::to_string(snapshot.mStandingOn.getType()));
            }
            if (!movement.mActors.emplace(key, std::move(snapshot.mState)).second)
                throw std::runtime_error("native movement capture has duplicate actor ownership");
        }
        const auto bound = resolveNativePhysicalBindings(
            *gameWorld.mPhysics, *MWMechanics::combatService(gameWorld), state, player, gameWorld.mResourceSystem->getVFS());
        const auto physical = gameWorld.mPhysics->captureActorRagdollSnapshots(bound.mBindings);
        // Validate every captured asset/body binding before replacing any local
        // cached projection. Unloaded/nonphysical actors remain in the map.
        for (const auto& [key, pose] : physical.mActors)
        {
            const auto& cached = state.mNativeActorRagdolls.at(key);
            if (pose.mAssetHash != cached.mAssetHash || pose.mBodies.size() != cached.mBodies.size())
                throw std::runtime_error("native physical save asset does not match the bound authority");
            for (std::size_t i = 0; i < pose.mBodies.size(); ++i)
                if (pose.mBodies[i].mRecord != cached.mBodies[i].mRecord
                    || pose.mBodies[i].mNodeRecord != cached.mBodies[i].mNodeRecord)
                    throw std::runtime_error("native physical save body does not match the bound authority");
        }
        for (const auto& [key, pose] : physical.mActors)
            state.mNativeActorRagdolls.at(key) = pose;
        state.mNativePhysicalBlendTimeCache = physical.mTimeCache;
    }

    void World::discardDisabledNativeCombatTargets(ESM4::RuntimeState& state)
    {
        const MWMechanics::OblivionSavedReferenceIndex references(state.mReferences);
        const auto disabled = [&](const ESM::FormKey& key) {
            const auto* reference = references.find(key);
            return reference && !reference->mEnabled;
        };
        std::erase_if(state.mNativeCombatEngagements, [&](const auto& pair) {
            return disabled(pair.first) || disabled(pair.second);
        });
        for (auto it = state.mCombatControllers.begin(); it != state.mCombatControllers.end();)
        {
            auto& targets = it->second;
            const auto removed = std::erase_if(targets, [&](const auto& entry) { return disabled(entry.mTarget); });
            if (disabled(it->first) || (removed && targets.empty()))
                it = state.mCombatControllers.erase(it);
            else
                ++it;
        }
        for (auto& [actor, melee] : state.mNativeMeleeStates)
            if (melee.mAiIntent && (disabled(actor) || disabled(melee.mAiIntent->mTarget)))
                melee.mAiIntent.reset();
    }

    ESM4::RuntimeState World::captureSessionState() const
    {
        ESM4::RuntimeState state;
        if (activeSnapshot(*this))
        {
            state.mPlayerScriptedAbilities = activeSnapshot(*this)->mPlayerScriptedAbilities;
            state.mPlayerSpellOverrides = activeSnapshot(*this)->mPlayerSpellOverrides;
            state.mQuestBookFlags = activeSnapshot(*this)->mQuestBookFlags;
            state.mItemValues = activeSnapshot(*this)->mItemValues;
            state.mHidePlayerQuestItems = activeSnapshot(*this)->mHidePlayerQuestItems;
            state.mCellPublicFlags = activeSnapshot(*this)->mCellPublicFlags;
            state.mCellOwners = activeSnapshot(*this)->mCellOwners;
            state.mCellDisplayNames = activeSnapshot(*this)->mCellDisplayNames;
            state.mPendingInteriorResets = activeSnapshot(*this)->mPendingInteriorResets;
            state.mIgnoreFriendlyHits = activeSnapshot(*this)->mIgnoreFriendlyHits;
            state.mPlayer.mAwardedSkillBooks = activeSnapshot(*this)->mPlayer.mAwardedSkillBooks;
            state.mDispositionModifiers = activeSnapshot(*this)->mDispositionModifiers;
            state.mFactionReactions = activeSnapshot(*this)->mFactionReactions;
            state.mPlayerFactionFlags = activeSnapshot(*this)->mPlayerFactionFlags;
            state.mNativePlayerFurniture = activeSnapshot(*this)->mNativePlayerFurniture;
            state.mNativeBoundAbilities = activeSnapshot(*this)->mNativeBoundAbilities;
            state.mNativeTrapContacts = activeSnapshot(*this)->mNativeTrapContacts;
            state.mNativeMagicProjectiles = activeSnapshot(*this)->mNativeMagicProjectiles;
            state.mNextMagicProjectile = activeSnapshot(*this)->mNextMagicProjectile;
            state.mNativeArrowProjectiles = activeSnapshot(*this)->mNativeArrowProjectiles;
            state.mNextArrowProjectile = activeSnapshot(*this)->mNextArrowProjectile;
            state.mFriendHitCounters = activeSnapshot(*this)->mFriendHitCounters;
            state.mCombatControllers = activeSnapshot(*this)->mCombatControllers;
        }
        state.mNextDynamicSerial = runtimeStorage()->mNextOblivionDynamicSerial;
        for (const auto& [plugin, fingerprint] : runtimeStorage()->mOblivionContentIdentities)
            state.mContent.push_back({ plugin, fingerprint });

        const ESM::EpochTimeStamp epoch = mTimeManager->getEpochTimeStamp();
        state.mClock = { epoch.mYear, epoch.mMonth, epoch.mDay, epoch.mGameHour,
            mTimeManager->getGameTimeScale() };

        const ESM::FormKeyResolver resolver(mContentFiles);
        state.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        // Class stat access still uses the historical mutable Ptr API even for read-only save serialization.
        const MWWorld::Ptr player = const_cast<World*>(this)->getPlayerPtr();
        if (player.isEmpty())
            throw std::runtime_error("TES4 runtime-state capture has no player reference");
        state.mPlayer.mPosition = player.getRefData().getPosition();
        if (player.isInCell())
        {
            const MWWorld::Cell* cell = player.getCell()->getCell();
            if (cell->isExterior() && cell->isEsm4())
            {
                const ESM::ExteriorCellLocation location = ESM::positionToExteriorCellLocation(
                    player.getRefData().getPosition().pos[0], player.getRefData().getPosition().pos[1],
                    cell->getWorldSpace());
                if (const ESM4::Cell* nativeCell = mStore.get<ESM4::Cell>().searchExterior(location))
                    state.mPlayer.mCell = nativeCell->mFormKey;
            }
            if (state.mPlayer.mCell.isNull())
            {
                const ESM::RefId cellId = cell->getId();
                if (const ESM::FormId* formId = cellId.getIf<ESM::FormId>())
                    state.mPlayer.mCell = resolver.toFormKey(*formId);
                else if (cell->isEsm4())
                    // ESM4 exterior cells can be represented by a synthesized
                    // world-model RefId while their native identity remains on
                    // the variant. Runtime state must retain that stable key.
                    state.mPlayer.mCell = cell->getEsm4().mFormKey;
            }
        }
        const MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
        const auto addDynamicStat = [&state](std::string_view name, const MWMechanics::DynamicStat<float>& value) {
            const std::string prefix(name);
            state.mPlayer.mActorValues.emplace(prefix + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(prefix + ".modifier", value.getModifier());
            state.mPlayer.mActorValues.emplace(prefix + ".current", value.getCurrent());
        };
        addDynamicStat("health", stats.getHealth());
        addDynamicStat("magicka", stats.getMagicka());
        addDynamicStat("fatigue", stats.getFatigue());
        state.mPlayer.mActorValues.emplace("level", stats.getLevel());
        state.mPlayer.mActorValues.emplace("encumbrance", player.getClass().getEncumbrance(player));
        state.mPlayer.mActorValues.emplace("carryweight", player.getClass().getCapacity(player));
        static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility", "speed",
            "endurance", "personality", "luck" };
        for (std::size_t i = 0; i < attributeNames.size(); ++i)
        {
            const MWMechanics::AttributeValue& value = stats.getAttribute(ESM::Attribute::indexToRefId(i));
            state.mPlayer.mActorValues.emplace(std::string(attributeNames[i]) + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(std::string(attributeNames[i]) + ".modifier", value.getModifier());
        }
        static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics, ESM::Skill::LongBlade,
            ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand, ESM::Skill::HeavyArmor,
            ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration, ESM::Skill::Destruction,
            ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration, ESM::Skill::Acrobatics,
            ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile, ESM::Skill::Security,
            ESM::Skill::Sneak, ESM::Skill::Speechcraft };
        static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt", "handtohand",
            "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
            "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
            "speechcraft" };
        const MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
        state.mPlayer.mActorValues.emplace("breath_time.current", npcStats.getTimeToStartDrowning());
        for (std::size_t i = 0; i < skillIds.size(); ++i)
        {
            const MWMechanics::SkillValue& value = npcStats.getSkill(ESM::RefId(skillIds[i]));
            state.mPlayer.mActorValues.emplace(std::string(skillNames[i]) + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(std::string(skillNames[i]) + ".modifier", value.getModifier());
        }
        const ESM::NPC* playerBase = player.get<ESM::NPC>()->mBase;
        state.mPlayer.mName = playerBase->mName;
        if (const ESM::FormId* race = playerBase->mRace.getIf<ESM::FormId>())
            state.mPlayer.mRace = resolver.toFormKey(*race);
        if (const ESM::FormId* characterClass = playerBase->mClass.getIf<ESM::FormId>())
            state.mPlayer.mClass = resolver.toFormKey(*characterClass);
        else
            state.mPlayer.mClass = ESM::FormKey::dynamic("player-class", 1);
        const ESM::RefId& birthSign = mPlayer->getBirthSign();
        if (const ESM::FormId* sign = birthSign.getIf<ESM::FormId>())
            state.mPlayer.mBirthSign = resolver.toFormKey(*sign);
        state.mPlayer.mFemale = !playerBase->isMale();
        state.mPlayer.mCharacterGenerationFlags = Oblivion::playerState(*mPlayer).getCharacterGenerationFlags();
        state.mPlayer.mCharacterGeneration = Oblivion::playerState(*mPlayer).getCharacterGenerationState();
        state.mPlayer.mAppearance = Oblivion::playerState(*mPlayer).appearance();

        // Player and native actor transactions serialize the same live
        // metadata; preserve Player-only hotkey assignments in that adapter.
        state.mPlayer.mInventory = MWWorld::Game::captureInventory(*this, player);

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
        for (const ESM4::GlobalVariable& global : mStore.get<ESM4::GlobalVariable>())
        {
            if (global.mEditorId.empty())
                continue;
            const ESM::Variant& value = mGlobalVariables[GlobalVariableName(runtimeGlobalName(global.mEditorId))];
            ESM4::RuntimeValue runtimeValue;
            if (value.getType() == ESM::VT_Float)
                runtimeValue = static_cast<double>(value.getFloat());
            else if (value.getType() == ESM::VT_String)
                runtimeValue = value.getString();
            else
                runtimeValue = static_cast<std::int64_t>(value.getInteger());
            state.mGlobals.emplace(resolver.toFormKey(global.mId), std::move(runtimeValue));
        }

        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> previousReferences;
        if (activeSnapshot(*this))
            for (const ESM4::RuntimeReferenceState& reference : activeSnapshot(*this)->mReferences)
                previousReferences.emplace(reference.mKey, &reference);



        auto& worldModel = const_cast<WorldModel&>(mWorldModel);
        try
        {
        worldModel.forEachLoadedCellStore([&](CellStore& cell) {
            cell.forEachConst(
                [&](const ConstPtr& ptr) {
                    // CellStore visitors may expose a placeholder while a
                    // reference is being removed. It has no stable identity
                    // or MWClass and cannot contribute to a TES4 save.
                    if (ptr.isEmpty())
                        return true;
                    const ESM::FormKey key = ptr.getCellRef().getFormKey();
                    if (key.isNull())
                        return true;
                    try
                    {
                        const auto previous = previousReferences.find(key);
                        state.mReferences.push_back(MWWorld::Game::captureLiveReference(*this, ptr, resolver,
                            previous != previousReferences.end() ? previous->second : nullptr));
                        return true;
                    }
                    catch (const std::exception& error)
                    {
                        throw std::runtime_error("TES4 runtime-state reference " + key.serialize()
                            + " capture failed: " + std::string(error.what()));
                    }
                },
                true);
        });
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error("TES4 runtime-state reference capture failed: " + std::string(error.what()));
        }
        // Retain state for references with no live projection, including
        // conversations and investments from a previous cell.
        if (activeSnapshot(*this))
        {
            std::set<ESM::FormKey> captured;
            for (const ESM4::RuntimeReferenceState& reference : state.mReferences)
                captured.insert(reference.mKey);
            for (const ESM4::RuntimeReferenceState& reference : activeSnapshot(*this)->mReferences)
                if ((reference.mKey.isDynamic() || reference.mCustomState.contains(mapMarkerRevealKey)
                        || reference.mCustomState.contains(ESM4::PlayerProvokedKey)
                        || reference.mCustomState.contains(CaughtPickpocketKey)
                        || reference.mCustomState.contains(InvestmentGoldKey)
                        || reference.mCustomState.contains("native.dialogue.talked_to_player")
                        || std::ranges::any_of(reference.mCustomState, [](const auto& item) {
                            return item.first.starts_with(ESM4::HeardDialoguePrefix);
                        })
                        || reference.mCustomState.contains("native.fire.spell")
                        || !readOblivionCharms(reference).empty()
                        || reference.mCustomState.contains("native.package.lock_projection_pending")
                        || reference.mCustomState.contains(MWMechanics::OblivionAiService::DoorAccessKey)
                        || reference.mCustomState.contains(OblivionScriptManager::NoRumorsKey)
                        || reference.mCustomState.contains(OblivionScriptManager::ActorAiDisabledKey)
                        || reference.mCustomState.contains("obscript.unconscious")
                        || reference.mCustomState.contains("obscript.force_run")
                        || reference.mCustomState.contains("obscript.force_sneak")
                        || reference.mCustomState.contains("native.levelled_actor.level")
                        || isUnresolvedOblivionLevelledPlacement(mStore, reference))
                    && !captured.contains(reference.mKey))
                    state.mReferences.push_back(reference);
        }
        std::sort(state.mReferences.begin(), state.mReferences.end(), [](const auto& left, const auto& right) {
            return left.mKey < right.mKey;
        });
        if (const auto* scripts = scriptHost(*this))
            scripts->capture(state);
        if (const auto* ai = MWMechanics::packageService(*this))
            ai->capture(state);
        if (activeSnapshot(*this))
            for (const auto& [name, value] : activeSnapshot(*this)->mPlayer.mActorValues)
                state.mPlayer.mActorValues.try_emplace(name, value);
        state.mPlayer.mActorValues.try_emplace(std::string(ESM4::PlayerMurdererKey), 0.0);
        if (MWMechanics::combatService(*this))
        {
            if (MWMechanics::combatService(*this)->playerReputation())
                state.mPlayer.mActorValues.erase("infamy");
            MWMechanics::combatService(*this)->capture(state);
            discardDisabledNativeCombatTargets(state);
        }
        const auto& playerDrops = player.getCellRef().getNativeDropRelations();
        auto playerReference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
            [&](const auto& reference) { return reference.mKey == state.mPlayer.mReference; });
        if (!playerDrops.empty() || playerReference != state.mReferences.end())
        {
            if (playerReference == state.mReferences.end())
            {
                ESM4::RuntimeReferenceState reference;
                reference.mKey = state.mPlayer.mReference;
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& entry) { return entry.mActor == state.mPlayer.mReference; });
                if (values == state.mNativeActorValues.end())
                    throw std::invalid_argument("Player dropped list has no native actor authority");
                reference.mBase = values->mBase;
                reference.mEnabled = player.getRefData().isEnabled();
                reference.mCell = state.mPlayer.mCell;
                reference.mPosition = state.mPlayer.mPosition;
                state.mReferences.push_back(std::move(reference));
                playerReference = std::prev(state.mReferences.end());
            }
            playerReference->mDropRelations = playerDrops;
            std::sort(state.mReferences.begin(), state.mReferences.end(), [](const auto& a, const auto& b) {
                return a.mKey < b.mKey;
            });
        }
        MWWorld::Game::capturePhysicalState(*this, state, player);
        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> physicalReferences;
        for (const auto& reference : state.mReferences) physicalReferences.emplace(reference.mKey, &reference);
        std::erase_if(state.mNativeLooseWeapons, [&](const auto& entry) {
            const auto found = physicalReferences.find(entry.first);
            return found == physicalReferences.end() || found->second->mDeleted;
        });
        const auto normalizeNativeInventory = [](std::vector<ESM4::RuntimeInventoryItem>& inventory) {
            for (ESM4::RuntimeInventoryItem& item : inventory)
                if (item.mCount < 0)
                    item.mCount = item.mCount == std::numeric_limits<std::int32_t>::min()
                        ? std::numeric_limits<std::int32_t>::max()
                        : -item.mCount;
            ESM4::normalizeInventory(inventory);
        };
        normalizeNativeInventory(state.mPlayer.mInventory);
        for (ESM4::RuntimeReferenceState& reference : state.mReferences)
            normalizeNativeInventory(reference.mInventory);
        state.validate();
        return state;
    }
}
