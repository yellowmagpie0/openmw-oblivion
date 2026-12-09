#include "worldimp.hpp"
#include "cellstore.hpp"
#include "class.hpp"
#include "esmstore.hpp"
#include "inventorystore.hpp"
#include "oblivionactorstats.hpp"
#include "oblivioncombatdata.hpp"
#include "oblivionlevelled.hpp"
#include "oblivionprofileservices.hpp"
#include "oblivionspawn.hpp"
#include "oblivionscriptmanager.hpp"
#include "ptr.hpp"
#include "savedreference.hpp"
#include "scene.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/oblivioncombat.hpp"
#include "../mwrender/renderingmanager.hpp"
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/misc/constants.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace MWWorld
{
    namespace
    {
        struct SpawnTemplate
        {
            ESM::FormKey mKey;
            ESM::FormId mScriptId;
            bool mNpc;
        };

        std::optional<SpawnTemplate> spawnTemplate(const ESMStore& store, ESM::FormId id)
        {
            if (const auto* npc = store.get<ESM4::Npc>().search(id); npc && !(npc->mFlags & ESM4::Rec_Deleted))
                return SpawnTemplate{ npc->mFormKey, npc->mScriptId, true };
            if (const auto* creature = store.get<ESM4::Creature>().search(id);
                creature && !(creature->mFlags & ESM4::Rec_Deleted))
                return SpawnTemplate{ creature->mFormKey, creature->mScriptId, false };
            return std::nullopt;
        }

        std::optional<SpawnTemplate> placedActorTemplate(const ESMStore& store, const ESM::FormKey& actor)
        {
            const auto* placement = actor.isContent() ? store.get<ESM4::Reference>().search(actor) : nullptr;
            const auto* list = placement ? store.get<ESM4::LevelledCreature>().search(placement->mBaseObj) : nullptr;
            return list && !list->mTemplate.isZeroOrUnset() ? spawnTemplate(store, list->mTemplate) : std::nullopt;
        }

        std::optional<World::OblivionActorCopyIdentity> actorCopyIdentity(const ESM4::RuntimeReferenceState& reference)
        {
            const auto& custom = reference.mCustomState;
            const auto level = custom.find("native.copy.level");
            if (level == custom.end())
                return std::nullopt;
            const auto name = custom.find("native.copy.name");
            const auto race = custom.find("native.copy.race");
            const auto female = custom.find("native.copy.female");
            const auto* levelValue = std::get_if<std::int64_t>(&level->second);
            const auto* nameValue = name == custom.end() ? nullptr : std::get_if<std::string>(&name->second);
            const auto* raceValue = race == custom.end() ? nullptr : std::get_if<std::string>(&race->second);
            const auto* femaleValue = female == custom.end() ? nullptr : std::get_if<bool>(&female->second);
            if (!levelValue || *levelValue < 1 || *levelValue > 32767 || !nameValue
                || ((race != custom.end() || female != custom.end()) && (!raceValue || !femaleValue)))
                throw std::invalid_argument("Invalid native actor copy identity");
            World::OblivionActorCopyIdentity result{*nameValue, {}, false, static_cast<int>(*levelValue)};
            if (raceValue)
            {
                result.mRace = ESM::FormKey::deserialize(*raceValue);
                if (!result.mRace.isContent() || result.mRace.serialize() != *raceValue)
                    throw std::invalid_argument("Invalid native actor copy race");
                result.mFemale = *femaleValue;
            }
            return result;
        }
    }

    std::optional<World::OblivionActorCopyIdentity> World::getOblivionActorCopyIdentity(const ESM::FormKey& actor) const
    {
        if (mPendingOblivionRuntimeState)
        {
            const auto& references = mPendingOblivionRuntimeState->mReferences;
            const auto reference = std::ranges::find(references, actor, &ESM4::RuntimeReferenceState::mKey);
            if (reference != references.end())
                return actorCopyIdentity(*reference);
        }
        if (const auto* reference = findOblivionSavedReference(actor))
            return actorCopyIdentity(*reference);
        return std::nullopt;
    }

    std::optional<OblivionVisualAbility> World::getOblivionActorVisualAbility(const ESM::FormKey& actor) const
    {
        if (mPendingOblivionRuntimeState)
        {
            const auto& references = mPendingOblivionRuntimeState->mReferences;
            const auto reference = std::ranges::find(references, actor, &ESM4::RuntimeReferenceState::mKey);
            if (reference != references.end())
                return resolveOblivionReferenceVisualAbility(mStore, *reference);
        }
        if (const auto* reference = findOblivionSavedReference(actor))
            return resolveOblivionReferenceVisualAbility(mStore, *reference);
        return std::nullopt;
    }

    std::optional<ESM::FormKey> World::getOblivionCopiedActorCombatStyle(const ESM::FormKey& actor) const
    {
        if (const auto* reference = findOblivionSavedReference(actor))
            return oblivionCopiedActorCombatStyle(*reference);
        return std::nullopt;
    }

    bool World::setOblivionCopiedActorCombatStyle(const ESM::FormKey& actor, const ESM::FormKey& style)
    {
        auto* reference = actor.isDynamic() ? findOblivionSavedReference(actor) : nullptr;
        if (!reference || !actorCopyIdentity(*reference))
            return false;
        const auto policy = resolveOblivionCombatPolicy(
            mStore, reference->mBase, buildOblivionCombatDefaults(mStore), style);
        if (oblivionCopiedActorCombatStyle(*reference) != style)
        {
            reference->mCustomState[std::string(OblivionCopiedActorCombatStyleKey)] = style.serialize();
            const auto* melee = mOblivionCombat->findMeleeState(actor);
            if (melee && melee->mAiIntent && melee->mAiIntent->mStyle != policy.mStyle)
                mOblivionCombat->clearMeleeAiIntent(actor);
        }
        return true;
    }

    void World::migrateOblivionGroveCopy(ESM4::RuntimeState& state) const
    {
        const auto form = [](unsigned id) { return ESM::FormKey::content("oblivion.esm", id); };
        const auto quest = std::ranges::find(state.mQuests, form(0x0135b2), &ESM4::RuntimeQuestState::mQuest);
        if (quest == state.mQuests.end() || !std::ranges::binary_search(quest->mCompletedStages, 150))
            return;
        const auto stone = std::ranges::find_if(state.mScriptInstances, [&](const auto& instance) {
            return instance.mContext == form(0x016b88)
                && instance.mUnit == "content:oblivion.esm:0aee99@oblivion.esm/object/unit=0";
        });
        if (stone == state.mScriptInstances.end())
            return;

        const auto oldBase = std::ranges::find(state.mNativeActorBases, form(7), &ESM4::RuntimeActorBaseOverride::mBase);
        const auto style = form(0x097608);
        if (oldBase == state.mNativeActorBases.end() || oldBase->mCombatStyle != style || !oldBase->mFactions)
            return;

        for (const auto& local : stone->mLocals)
        {
            const auto* key = std::get_if<ESM::FormKey>(&local);
            if (!key || !key->isDynamic() || key->mNamespace != "native-reference")
                continue;
            const auto mirror = std::ranges::find(state.mReferences, *key, &ESM4::RuntimeReferenceState::mKey);
            if (mirror == state.mReferences.end() || mirror->mBase != oldBase->mBase
                || mirror->mCell != form(0x01033d) || mirror->mCustomState.contains("native.copy.level"))
                continue;
            const auto source = mirror->mCustomState.find("native.spawn.source");
            const auto level = mirror->mCustomState.find("native.spawn.player_level");
            if (source == mirror->mCustomState.end() || source->second != ESM4::RuntimeValue(state.mPlayer.mReference.serialize())
                || level == mirror->mCustomState.end() || !mStore.get<ESM4::Race>().search(state.mPlayer.mRace))
                return;
            const auto values = std::ranges::find(state.mNativeActorValues, *key, &ESM4::RuntimeActorValues::mActor);
            const auto player = std::ranges::find(
                state.mNativeActorValues, state.mPlayer.mReference, &ESM4::RuntimeActorValues::mActor);
            if (values == state.mNativeActorValues.end() || player == state.mNativeActorValues.end())
                return;

            // The old copy shared the authored Player base. Preserve the encounter's
            // Health, Speed, damage and combat position while moving its edits off that base.
            for (std::size_t value = 0; value < 33; ++value)
                if (value != 4 && value != 8 && value != 11)
                    values->mValues[value].mBase = player->mValues[value].mBase;
            mirror->mCustomState["native.copy.level"] = level->second;
            mirror->mCustomState["native.copy.name"] = state.mPlayer.mName;
            mirror->mCustomState["native.copy.race"] = state.mPlayer.mRace.serialize();
            mirror->mCustomState["native.copy.female"] = state.mPlayer.mFemale;
            mirror->mCustomState[std::string(OblivionCopiedActorCombatStyleKey)] = style.serialize();
            const auto visual = form(0x016eb5);
            if (const auto* spell = mStore.get<ESM4::Spell>().search(visual);
                spell && resolveOblivionLoopingVisualAbility(mStore, *spell))
                mirror->mCustomState[std::string(OblivionActorVisualAbilityKey)] = visual.serialize();
            setOblivionSpawnFactions(*mirror, *oldBase->mFactions);
            const auto evilSolo = form(0x0c45b2);
            constexpr std::array removed{0x022296u, 0x024164u, 0x035e99u, 0x03ab39u, 0x02228fu, 0x02f872u, 0x026de8u};
            std::erase_if(*oldBase->mFactions, [&](const auto& entry) {
                return entry.mFaction == evilSolo || (entry.mRank == -1 && std::ranges::any_of(removed,
                    [&](unsigned id) { return entry.mFaction == form(id); }));
            });
            std::erase_if(oldBase->mValues, [](const auto& entry) {
                return entry.mActorValue == 4 || entry.mActorValue == 8;
            });
            oldBase->mCombatStyle.reset();
            return;
        }
    }

    std::optional<ESM::FormKey> World::getOblivionReferenceScriptOverride(const ESM::FormKey& actor) const
    {
        if (const auto actorTemplate = placedActorTemplate(mStore, actor))
            return ESM::FormKeyResolver(mContentFiles).toFormKey(actorTemplate->mScriptId);
        if (!actor.isDynamic() || actor.mNamespace != "native-reference") return {};
        if (!mPendingOblivionRuntimeState)
        {
            const auto* reference = findOblivionSavedReference(actor);
            return reference ? oblivionSpawnScript(*reference) : std::nullopt;
        }
        const auto* state = mPendingOblivionRuntimeState ? mPendingOblivionRuntimeState.get() : mOblivionRuntimeState.get();
        if (state)
            for (const auto& reference : state->mReferences)
                if (reference.mKey == actor) return oblivionSpawnScript(reference);
        return {};
    }

    std::vector<ESM4::ActorFaction> World::getOblivionReferenceFactions(const ESM::FormKey& actor) const
    {
        const auto* state = mPendingOblivionRuntimeState ? mPendingOblivionRuntimeState.get() : mOblivionRuntimeState.get();
        if (const auto actorTemplate = placedActorTemplate(mStore, actor))
            return getOblivionActorFactions(actorTemplate->mKey);
        if (state && actor.isDynamic() && actor.mNamespace == "native-reference")
            for (const auto& reference : state->mReferences)
                if (reference.mKey == actor)
                    if (const auto factions = oblivionSpawnFactions(reference))
                    {
                        const ESM::FormKeyResolver resolver(mContentFiles);
                        std::vector<ESM4::ActorFaction> result;
                        for (const auto& entry : *factions)
                        {
                            const auto id = resolver.toFormId(entry.mFaction);
                            if (!id) throw std::invalid_argument("Unresolved spawned actor faction");
                            result.push_back({id->toUint32(), entry.mRank, 0, 0, 0});
                        }
                        return result;
                    }
        const auto base = getOblivionReferenceBaseKey(actor);
        return base ? getOblivionActorFactions(*base) : std::vector<ESM4::ActorFaction>{};
    }

    void World::validateOblivionSpawn(const ESM4::RuntimeReferenceState& reference) const
    {
        const auto& custom = reference.mCustomState;
        const bool spawned = std::ranges::any_of(custom,
            [](const auto& entry) { return entry.first.starts_with("native.spawn."); });
        if (!spawned) return;
        if (custom.contains("native.spawn.inventory_pending"))
            throw std::invalid_argument("Native spawned actor inventory construction is incomplete");
        const auto key = [&](const char* name) {
            const auto found = custom.find(name);
            const auto* value = found == custom.end() ? nullptr : std::get_if<std::string>(&found->second);
            if (!value) throw std::invalid_argument("Missing native spawn provenance");
            const auto result = ESM::FormKey::deserialize(*value);
            if (result.isNull() || result.serialize() != *value)
                throw std::invalid_argument("Invalid native spawn provenance");
            return result;
        };
        if (!reference.mKey.isDynamic() || reference.mKey.mNamespace != "native-reference")
            throw std::invalid_argument("Native spawn must own a dynamic reference identity");
        const auto source = key("native.spawn.source");
        if (!source.isContent() && source != ESM::FormKey::dynamic("player", 1) && !(source.isDynamic() && source.mNamespace == "native-reference"))
            throw std::invalid_argument("Invalid native spawn anchor identity");
        const auto requested = key("native.spawn.requested_base");
        const auto levelIt = custom.find("native.spawn.player_level");
        const auto* level = levelIt == custom.end() ? nullptr : std::get_if<std::int64_t>(&levelIt->second);
        if (!level || *level < 1 || *level > 32767)
            throw std::invalid_argument("Invalid native spawn level");
        const auto* list = mStore.get<ESM4::LevelledCreature>().search(requested);
        if (list ? !oblivionLevelledActorListContains(mStore, requested, reference.mBase, int(*level))
                 : requested != reference.mBase)
            throw std::invalid_argument("Saved native spawn is not eligible in its original list");
        const auto copy = actorCopyIdentity(reference);
        if (const auto style = oblivionCopiedActorCombatStyle(reference))
            resolveOblivionCombatPolicy(mStore, reference.mBase, buildOblivionCombatDefaults(mStore), style);
        if (copy)
        {
            if (list || (!copy->mRace.isNull()
                    && (source != ESM::FormKey::dynamic("player", 1)
                        || !mStore.get<ESM4::Npc>().search(reference.mBase)
                        || !mStore.get<ESM4::Race>().search(copy->mRace))))
                throw std::invalid_argument("Invalid saved native actor copy source");
        }
        const auto script = oblivionSpawnScript(reference);
        const auto factions = oblivionSpawnFactions(reference);
        if (list && !list->mTemplate.isZeroOrUnset())
        {
            const auto actorTemplate = spawnTemplate(mStore, list->mTemplate);
            const ESM::FormKeyResolver resolver(mContentFiles);
            if (!actorTemplate || (actorTemplate->mNpc ? !mStore.get<ESM4::Npc>().search(reference.mBase)
                                                       : !mStore.get<ESM4::Creature>().search(reference.mBase))
                || key("native.spawn.template") != actorTemplate->mKey
                || !script || *script != resolver.toFormKey(actorTemplate->mScriptId) || !factions
                || !supportsOblivionLevelledActor(mStore, requested, int(*level), true, true))
                throw std::invalid_argument("Invalid saved native actor template");
            if (!script->isNull() && !mStore.get<ESM4::Script>().search(*script))
                throw std::invalid_argument("Missing spawned actor script");
        }
        else if (script || (factions && !copy) || custom.contains("native.spawn.template"))
            throw std::invalid_argument("Unexpected native actor template snapshot");
        if (factions)
            for (const auto& entry : *factions)
            {
                const auto* faction = mStore.get<ESM4::Faction>().search(entry.mFaction);
                if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                    throw std::invalid_argument("Missing spawned actor faction");
            }
    }

    std::optional<ESM::FormKey> World::placeOblivionItemAt(
        const Ptr& anchor, const ESM::FormKey& base, const Ptr& source, int count)
    {
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto baseId = resolver.toFormId(base);
        if (!baseId || !mStore.getFormKeyIndex().resolve(base)
            || !OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*baseId)))
            return std::nullopt;
        if (mGameProfile != ESM::GameProfile::Oblivion || mPendingOblivionRuntimeState
            || anchor.isEmpty() || !anchor.isInCell() || anchor.mRef->isDeleted() || !mWorldScene)
            throw std::invalid_argument("Native PlaceAtMe item requires a placed reference");
        CellStore& cell = *anchor.getCell();
        const auto* cellId = cell.getCell()->getId().getIf<ESM::FormId>();
        if (!cellId)
            throw std::invalid_argument("Native PlaceAtMe item anchor has no original cell identity");
        std::unique_ptr<InventoryStore::PreparedItemRemoval> removal;
        std::optional<CellRef> dropper;
        ESM::FormKey dropperKey;
        const bool playerSource = !source.isEmpty() && anchor == getPlayerPtr();
        if (!source.isEmpty())
        {
            auto& inventory = anchor.getClass().getInventoryStore(anchor);
            const CellRef& stack = source.getCellRef();
            if (count <= 0 || source.getContainerStore() != &inventory || !stack.getNativeScriptOwner().isNull()
                || stack.getNativeBoundSource())
                throw std::invalid_argument("Native Drop requires a transferable inventory stack");
            removal = inventory.prepareItemRemoval(source, count);
            if (removal->getCount() != count)
                throw std::invalid_argument("Native Drop quantity exceeds the available stack");
            dropperKey = playerSource ? ESM::FormKey::dynamic("player", 1) : anchor.getCellRef().getFormKey();
            dropper.emplace(anchor.getCellRef());
        }
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());

        auto keys = prepareOblivionDynamicReferenceKey();
        const auto key = keys->key();
        ESM4::Reference placed{};
        placed.mFormKey = key;
        placed.mParent = ESM::RefId(*cellId);
        placed.mParentKey = resolver.toFormKey(*cellId);
        placed.mBaseObj = *baseId;
        placed.mBaseKey = base;
        placed.mPos = anchor.getRefData().getPosition();
        if (dropper)
        {
            placed.mPos.rot[0] = placed.mPos.rot[1] = 0;
            if (mRendering && mWorldScene->isCellActive(cell))
            {
                const auto origin = placed.mPos.asVec3();
                const auto surface = mRendering->castRay(
                    origin + osg::Vec3f(0, 0, 20), origin - osg::Vec3f(0, 0, 128), true, true, false);
                if (surface.mHit)
                    placed.mPos.pos[2] = surface.mHitPointWorld.z();
            }
            const CellRef& stack = source.getCellRef();
            const auto owner = stack.getOwner();
            const auto global = stack.getNativeOwnershipGlobal();
            if (const auto* id = owner.getIf<ESM::FormId>())
                placed.mOwner = *id;
            if (const auto* id = global.getIf<ESM::FormId>())
                placed.mGlobal = *id;
            placed.mFactionRank = stack.getNativeOwnershipRank();
            placed.mScale = stack.getNativeItemScale().value_or(1.f);
        }
        auto insertion = prepareSavedNativeReference(mStore, cell, placed);
        const Ptr item = insertion->get();
        if (dropper)
        {
            const CellRef& stack = source.getCellRef();
            item.getCellRef().setCount(count);
            if (const auto condition = stack.getNativeItemCondition())
                item.getCellRef().setNativeItemCondition(*condition);
            item.getCellRef().setEnchantmentCharge(stack.getEnchantmentCharge());
            item.getCellRef().setNativeWeaponPoison(stack.getNativeWeaponPoison());
            ESM4::DropRelations dropped;
            dropped.mDropper = dropperKey;
            item.getCellRef().setNativeDropRelations(std::move(dropped));
            auto relations = dropper->getNativeDropRelations();
            if (!relations.mItems)
                relations.mItems.emplace();
            relations.mItems->insert(relations.mItems->begin(), key);
            dropper->setNativeDropRelations(std::move(relations));
        }
        const std::array inserted{item};
        auto registry = mWorldModel.preparePtrReplacement({}, inserted);

        auto saved = captureOblivionLiveReference(item, resolver);
        auto& references = mOblivionRuntimeState->mReferences;
        references.reserve(references.size() + 1);
        if (!keys->isValid() || !insertion->isValid() || !registry.isValid()
            || (removal && !removal->isValid()))
            throw std::logic_error("Stale native item placement preparation");
        // Publish the inventory debit and placed reference before observers.
        if (!keys->commit() || (removal && (!removal->commit() || !anchor.getCellRef().swapNativeDropRelations(*dropper))))
            throw std::logic_error("Validated native item placement rejected");
        insertion->commit();
        registry.commit();
        references.insert(std::lower_bound(references.begin(), references.end(), key,
            [](const auto& ref, const auto& id) { return ref.mKey < id; }), std::move(saved));

        if (removal)
        {
            auto inventory = captureOblivionInventory(anchor);
            if (playerSource)
                mOblivionRuntimeState->mPlayer.mInventory = std::move(inventory);
            else if (auto* actor = findOblivionSavedReference(dropperKey))
            {
                actor->mInventory = std::move(inventory);
                actor->mDropRelations = anchor.getCellRef().getNativeDropRelations();
            }
            removal->notify();
        }
        if (mWorldScene->isCellActive(cell))
        {
            mWorldScene->addObjectToScene(item);
            if (mOblivionScriptManager)
                mOblivionScriptManager->dispatchObjectEvent(item, "onload");
        }
        Log(Debug::Info) << "Native PlaceAtMe item=" << key.serialize() << " base=" << base.serialize()
                         << " cell=" << placed.mParentKey.serialize();
        return key;
    }

    ESM::FormKey World::placeOblivionActorAt(const Ptr& anchor, const ESM::FormKey& base, bool copyActor,
        std::optional<ESM::Position> position)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || mPendingOblivionRuntimeState
            || anchor.isEmpty() || !anchor.isInCell() || anchor.mRef->isDeleted()
            || !mWorldScene || !mWorldScene->isCellActive(*anchor.getCell()))
            throw std::invalid_argument("Native PlaceAtMe requires a resident marker in an active cell");
        CellStore* cell = anchor.getCell();
        if (position && (!std::isfinite(position->pos[0]) || !std::isfinite(position->pos[1])))
            throw std::invalid_argument("Native PlaceAtMe offset produces a nonfinite position");
        if (position && cell->isExterior())
        {
            constexpr double extent = double(std::numeric_limits<int>::max()) * Constants::ESM4CellSizeInUnits;
            if (!(std::abs(position->pos[0]) < extent && std::abs(position->pos[1]) < extent))
                throw std::invalid_argument("Native PlaceAtMe offset exceeds the exterior coordinate range");
            const auto location = ESM::positionToExteriorCellLocation(
                position->pos[0], position->pos[1], cell->getCell()->getWorldSpace());
            cell = &mWorldModel.getExterior(location);
            if (!mWorldScene->isCellActive(*cell))
                throw std::invalid_argument("Native PlaceAtMe requires an active destination cell");
        }
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto requested = resolver.toFormId(base);
        if (!requested)
            throw std::invalid_argument("Native PlaceAtMe requires an original actor or leveled actor base");
        const int level = getPlayerPtr().getClass().getCreatureStats(getPlayerPtr()).getLevel();
        auto random = getPrng();
        auto selected = requested;
        const auto* list = mStore.get<ESM4::LevelledCreature>().search(*requested);
        std::optional<SpawnTemplate> actorTemplate;
        if (list)
        {
            if (!list->mTemplate.isZeroOrUnset())
            {
                actorTemplate = spawnTemplate(mStore, list->mTemplate);
                if (!actorTemplate)
                    throw std::invalid_argument("Unsupported native PlaceAtMe actor template");
            }
            if (!supportsOblivionLevelledActor(mStore, base, level, actorTemplate.has_value(), true))
                throw std::invalid_argument("Unsupported native PlaceAtMe leveled actor list");
            selected = selectOblivionLevelledActor(mStore, base, level, random);
        }
        if (!selected)
        {
            getPrng() = random;
            return {};
        }
        const auto* npc = mStore.get<ESM4::Npc>().search(*selected);
        const auto* creature = mStore.get<ESM4::Creature>().search(*selected);
        if ((!npc && !creature) || (npc && (npc->mFlags & ESM4::Rec_Deleted))
            || (creature && (creature->mFlags & ESM4::Rec_Deleted)))
            throw std::invalid_argument("Native PlaceAtMe currently requires a winning NPC or creature");
        if (actorTemplate && actorTemplate->mNpc != (npc != nullptr))
            throw std::invalid_argument("Native spawn template and selected actor have different types");
        const auto* cellId = cell->getCell()->getId().getIf<ESM::FormId>();
        if (!cellId)
            throw std::invalid_argument("Native PlaceAtMe marker has no original cell identity");
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());

        auto keys = prepareOblivionDynamicReferenceKey();
        const auto key = keys->key();
        ESM4::Reference placed{};
        placed.mFormKey = key;
        placed.mParent = ESM::RefId(*cellId);
        placed.mParentKey = resolver.toFormKey(*cellId);
        placed.mBaseObj = *selected;
        placed.mBaseKey = resolver.toFormKey(*selected);
        placed.mPos = position.value_or(anchor.getRefData().getPosition());
        auto insertion = prepareSavedNativeReference(mStore, *cell, placed);
        const Ptr actor = insertion->get();
        const std::array<Ptr, 1> inserted{actor};
        auto registry = mWorldModel.preparePtrReplacement({}, inserted);
        ESM4::RuntimeReferenceState saved;
        saved.mKey = key;
        saved.mBase = placed.mBaseKey;
        saved.mCell = placed.mParentKey;
        saved.mPosition = placed.mPos;
        const auto source = anchor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1) : anchor.getCellRef().getFormKey();
        saved.mCustomState["native.spawn.source"] = source.serialize();
        saved.mCustomState["native.spawn.requested_base"] = base.serialize();
        saved.mCustomState["native.spawn.player_level"] = std::int64_t(level);
        std::optional<ESM4::RuntimeActorValues> copiedValues;
        if (copyActor)
        {
            const int sourceLevel = anchor.getClass().getCreatureStats(anchor).getLevel();
            saved.mCustomState["native.copy.level"] = std::int64_t(sourceLevel);
            saved.mCustomState["native.copy.name"] = std::string(anchor.getClass().getName(anchor));
            std::vector<ESM4::RuntimeActorFaction> factions;
            for (const auto& faction : getOblivionReferenceFactions(source))
                factions.push_back({resolver.toFormKey(ESM::FormId::fromUint32(faction.faction)), faction.rank});
            setOblivionSpawnFactions(saved, factions);
            if (anchor == getPlayerPtr())
            {
                const auto& character = *anchor.get<ESM::NPC>()->mBase;
                if (const auto* race = character.mRace.getIf<ESM::FormId>())
                {
                    saved.mCustomState["native.copy.race"] = resolver.toFormKey(*race).serialize();
                    saved.mCustomState["native.copy.female"] = !character.isMale();
                }
            }

            if (const auto* values = mOblivionCombat ? mOblivionCombat->findActorValues(source) : nullptr)
            {
                copiedValues = resolveOblivionInitialNonPlayerValues(
                    mStore, key, placed.mBaseKey, std::uint16_t(level), ESM4::ActorValueProcess::Active);
                for (std::size_t value = 0; value < 33; ++value)
                    if (value != 11) // Encumbrance is computed from the copy's own inventory.
                        copiedValues->mValues[value].mBase = values->mValues[value].mBase;
                copiedValues->mNonPlayerFormHealth
                    = static_cast<std::int32_t>(mOblivionCombat->getScriptActorValue(source, 8, true, false, mStore));
                copiedValues->validate();
            }
            saved.mInventory = captureOblivionInventory(anchor);
            for (auto& item : saved.mInventory)
            {
                item.mHotkey = -1;
                item.mScriptOwner = {};
                item.mBoundSource.reset();
            }
        }
        else
            saved.mCustomState["native.spawn.inventory_pending"] = true;
        if (actorTemplate)
        {
            saved.mCustomState["native.spawn.template"] = actorTemplate->mKey.serialize();
            saved.mCustomState["native.spawn.script"] = resolver.toFormKey(actorTemplate->mScriptId).serialize();
            std::vector<ESM4::RuntimeActorFaction> factions;
            for (const auto& faction : getOblivionActorFactions(actorTemplate->mKey))
                factions.push_back({resolver.toFormKey(ESM::FormId::fromUint32(faction.faction)), faction.rank});
            setOblivionSpawnFactions(saved, factions);
        }
        auto& references = mOblivionRuntimeState->mReferences;
        references.reserve(references.size() + 1);
        if (!keys->isValid() || !insertion->isValid() || !registry.isValid() || !keys->commit())
            throw std::logic_error("Stale native PlaceAtMe preparation");
        insertion->commit();
        registry.commit();
        references.insert(std::lower_bound(references.begin(), references.end(), key,
            [](const auto& ref, const auto& id) { return ref.mKey < id; }), std::move(saved));
        getPrng() = random;

        // Commit the selected base before lazy actor/inventory construction.
        // Its native key and level remain authoritative across later loads.
        actor.getClass().getInventoryStore(actor);
        auto inventory = captureOblivionInventory(actor);
        auto& currentReferences = mOblivionRuntimeState->mReferences;
        const auto live = std::lower_bound(currentReferences.begin(), currentReferences.end(), key,
            [](const auto& ref, const auto& id) { return ref.mKey < id; });
        if (live == currentReferences.end() || live->mKey != key)
            throw std::logic_error("Native PlaceAtMe lost its published actor");
        live->mInventory = std::move(inventory);
        live->mCustomState.erase("native.spawn.inventory_pending");
        if (copiedValues)
            mOblivionCombat->publishNonPlayerValues(actor, std::move(*copiedValues));
        mWorldScene->addObjectToScene(actor);
        if (mOblivionScriptManager)
            mOblivionScriptManager->dispatchObjectEvent(actor, "onload");
        Log(Debug::Info) << "Native PlaceAtMe actor=" << key.serialize()
                         << " base=" << placed.mBaseKey.serialize()
                         << " requested=" << base.serialize()
                         << " source=" << anchor.getCellRef().getFormKey().serialize();
        return key;
    }

    World::PreparedOblivionDynamicReferenceKey::PreparedOblivionDynamicReferenceKey(
        World& owner, std::vector<ESM::FormKey> keys,
        std::unique_ptr<WorldModel::PreparedPtrReplacement> registry)
        : mOwner(&owner), mIdentity(owner.mOblivionDynamicReferenceIdentity),
          mKeys(std::move(keys)), mRegistry(std::move(registry)) {}

    bool World::PreparedOblivionDynamicReferenceKey::isValid() const noexcept
    {
        const auto identity = mIdentity.lock();
        // Never touch the borrowed World after destruction or address reuse.
        return identity && !mCommitted
            && identity == mOwner->mOblivionDynamicReferenceIdentity
            && mOwner->mNextOblivionDynamicSerial == mKeys.front().mValue
            && mRegistry->isValid();
    }

    bool World::PreparedOblivionDynamicReferenceKey::commit() noexcept
    {
        if (!isValid()) return false;
        mOwner->mNextOblivionDynamicSerial += mKeys.size();
        mCommitted = true;
        return true;
    }

    std::unique_ptr<World::PreparedOblivionDynamicReferenceKey>
    World::prepareOblivionDynamicReferenceKey()
    {
        return prepareOblivionDynamicReferenceKeys(1);
    }

    std::unique_ptr<World::PreparedOblivionDynamicReferenceKey>
    World::prepareOblivionDynamicReferenceKeys(std::size_t count)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            throw std::invalid_argument("native reference identity requires the Oblivion profile");
        if (count == 0)
            throw std::invalid_argument("native reference identity group must not be empty");
        if (mNextOblivionDynamicSerial == 0
            || count > std::numeric_limits<std::uint64_t>::max() - mNextOblivionDynamicSerial)
            throw std::overflow_error("native reference identity namespace is exhausted");
        const auto key = ESM::FormKey::dynamic("native-reference", mNextOblivionDynamicSerial);
        const auto check = [&](const ESM::FormKey& existing) {
            if (existing.isDynamic() && existing.mNamespace == key.mNamespace
                && existing.mValue >= key.mValue)
                throw std::invalid_argument("native reference serial would reuse an existing identity");
        };
        for (const auto& ptr : mWorldModel.getResidentPtrs())
            check(ptr.getCellRef().getFormKey());
        if (mOblivionRuntimeState)
            for (const auto& reference : mOblivionRuntimeState->mReferences)
                check(reference.mKey);
        auto registry = std::make_unique<WorldModel::PreparedPtrReplacement>(
            mWorldModel.preparePtrReplacement({}, {}));
        if (!mOblivionDynamicReferenceIdentity)
            mOblivionDynamicReferenceIdentity = std::make_shared<const char>();
        std::vector<ESM::FormKey> keys;
        keys.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
            keys.push_back(ESM::FormKey::dynamic("native-reference", mNextOblivionDynamicSerial + i));
        return std::unique_ptr<PreparedOblivionDynamicReferenceKey>(
            new PreparedOblivionDynamicReferenceKey(*this, std::move(keys), std::move(registry)));
    }
}
