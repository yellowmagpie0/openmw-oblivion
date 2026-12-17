#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/sequencegroup.hpp>
#include <components/esm4/randomdraw.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/debug/eventrecorder.hpp>

#include "../scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/world/oblivionroles.hpp>
#include <stdexcept>
#include <games/oblivion/rules/referenceflags.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/misc/strings/conversion.hpp>
#include <components/misc/strings/format.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/equipmentnotifications.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <games/oblivion/rules/nativeclampframe.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include <games/oblivion/world/oblivionweapondrop.hpp>
#include <games/oblivion/mechanics/oblivioncharactergen.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <apps/openmw/mwworld/savedreference.hpp>
#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <cmath>
#include <fstream>
#include <exception>
#include <limits>
#include <list>
#include <mutex>
#include <type_traits>
#include <vector>
#include <MyGUI_TextIterator.h>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadcrea.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadweap.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/files/conversion.hpp>
#include <components/esm3/loadnpc.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include "oblivionmelee.hpp"
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/world/oblivionspelloverrides.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwrender/npcanimation.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <games/oblivion/scene/obliviondropplacement.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <components/esm4/physicalframe.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/state/restorebindings.hpp>

namespace MWWorld
{
    namespace
    {
        std::uint16_t reactionGroup(const ESM4::NativeNpcBlockHitGroupInput& input, ESM4::MeleeReactionKind kind)
        {
            const auto base = kind == ESM4::MeleeReactionKind::BlockHit ? ESM4::SequenceGroup::BlockHit
                : kind == ESM4::MeleeReactionKind::Recoil ? ESM4::SequenceGroup::Recoil : ESM4::SequenceGroup::Stagger;
            return ESM4::SequenceGroup::withBase(ESM4::nativeNpcBlockHitGroup(input), base);
        }
    }

    std::uint64_t World::Game::beginPhysicalAction(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return 0;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            return 0;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key) || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return 0;
        // Validate the actual resident binding before issuing an identity.
        if (!player)
            static_cast<void>(MWMechanics::combatService(gameWorld)->getNonPlayerValue(actor, ESM4::AV::Health));
        return MWMechanics::combatService(gameWorld)->allocateAction(key);
    }

    bool World::Game::cancelPhysicalAction(World& gameWorld, std::uint64_t id, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->isActionPending(id, key))
            return false;
        if (!player)
            static_cast<void>(MWMechanics::combatService(gameWorld)->getNonPlayerValue(actor, ESM4::AV::Health));
        return MWMechanics::combatService(gameWorld)->consumeAction(id, key);
    }

    bool World::Game::rollPlayerPowerAttackSpeech(World& gameWorld)
    {
        if (!MWMechanics::combatService(gameWorld)) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        (void)MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::Health);
        const auto settings = resolveOblivionMeleeInputSettings(gameWorld.mStore);
        const auto before = MWMechanics::combatService(gameWorld)->combatRandomState();
        const auto draw = MWMechanics::combatService(gameWorld)->drawNativeRandom();
        const bool selected = ESM4::powerAttackSpeechRoll(draw, settings.mPowerAttackSpeechChance);
        Log(Debug::Verbose) << "M15 power input speech roll: raw=" << draw << " selected=" << selected
                            << " rng_before=" << before << " rng_after=" << MWMechanics::combatService(gameWorld)->combatRandomState();
        return selected;
    }

    void World::Game::dispatchPlayerPowerAttackSpeech(World& gameWorld, const Ptr& speaker)
    {
        if (!MWMechanics::combatService(gameWorld) || speaker.isEmpty() || speaker != gameWorld.getPlayerPtr()) return;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        (void)MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::Health);
        // Player6608A0 repeats the native sneaking predicate. Cached process
        // F5 is the equipped-bow flag (658597..6585B1); recheck equipment after
        // animation callbacks before entering automatic response selection.
        if (speaker.getClass().getCreatureStats(speaker).getStance(MWMechanics::CreatureStats::Stance_Sneak)
            && !gameWorld.isSwimming(speaker)) return;
        auto& inventory = speaker.getClass().getInventoryStore(speaker);
        if (const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight); right != inventory.end())
        {
            const auto id = OblivionProfileServices::nativeItemId(gameWorld.mStore, right->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            const auto* weapon = form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (weapon && weapon->mData.type == ESM4::WeaponType::Staff) return;
        }
        // Default-topic type2/subtype10 is PowerAttack, formE6. The native
        // Player path uses itself as listener and has no NPC scene-complexity
        // roll. INFO selection, M10 playback and results share the existing owner.
        if (auto* scripts = scriptHost(gameWorld))
            scripts->dispatchAutomaticDialogueResponse(gameWorld.mStore.findEsm4FormKey("PowerAttack").value_or(ESM::FormKey{}), speaker, speaker);
    }

    bool World::Game::prepareBlockHitReaction(World& gameWorld, std::uint64_t id, const Ptr& victim,
        MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        return MWWorld::Game::prepareContactReaction(gameWorld, id, victim, ESM4::MeleeReactionKind::BlockHit, false, deltas);
    }

    bool World::Game::prepareStaggerReaction(World& gameWorld, std::uint64_t id, const Ptr& victim,
        MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        return MWWorld::Game::prepareContactReaction(gameWorld, id, victim, ESM4::MeleeReactionKind::Stagger, false, deltas);
    }

    bool World::Game::prepareCounterStrike(World& gameWorld, const Ptr& actor, MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || !deltas.mVictimCounterRequested || deltas.mVictimCounter)
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        if (!animation) return true; // No live AnimData: the numerical block still commits.
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* previous = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        try
        {
            const bool drawn = actor.getClass().getCreatureStats(actor).getDrawState() == MWMechanics::DrawState::Weapon;
            if (!drawn) return false;
            ESM4::NativeNpcBlockHitGroupInput groupInput;
            groupInput.mWeaponDrawn115 = drawn;
            ESM::FormKey weaponBase;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            if (const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
                right != inventory.end() && right->getType() == ESM::REC_WEAP
                    && std::none_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                        return change.mOwner == actor && change.mItem == *right
                            && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None
                            && !(player && gameWorld.getGodModeState());
                    }))
            {
                const auto item = OblivionProfileServices::nativeItemId(gameWorld.mStore, right->getCellRef().getRefId());
                const auto* form = item.getIf<ESM::FormId>();
                const auto* weapon = form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
                if (!weapon || weapon->mData.type > ESM4::WeaponType::Bow) return false;
                groupInput.mWeaponType = static_cast<std::uint8_t>(weapon->mData.type);
                weaponBase = ESM::FormKeyResolver(gameWorld.getContentFiles()).toFormKey(*form);
            }
            // A shield overrides only groups27/28, never Counter29.
            groupInput.mMovementFlags
                = static_cast<std::uint16_t>((gameWorld.isSwimming(actor) ? ESM4::SequenceGroup::SwimFlag : 0)
                    | (gameWorld.isFlying(actor) ? ESM4::SequenceGroup::FlyFlag : 0)
                    | (actor.getClass().getCreatureStats(actor).getStance(MWMechanics::CreatureStats::Stance_Sneak)
                            ? ESM4::SequenceGroup::SneakFlag
                            : 0));
            const auto requested = ESM4::SequenceGroup::withBase(
                ESM4::nativeNpcBlockHitGroup(groupInput), ESM4::SequenceGroup::BlockAttack);
            const auto& bodyCatalog = animation->getNativeCounterCatalog();
            auto* first = player ? animation->getPlaybackPeer() : nullptr;
            if (player && !first) return false;
            const auto& activeCatalog = player && gameWorld.isFirstPerson() ? first->getNativeCounterCatalog() : bodyCatalog;
            std::vector<std::uint16_t> available;
            for (const auto& entry : activeCatalog) available.push_back(entry.mNativeGroup);
            const auto selected = ESM4::resolveNativeCounterSequenceGroup(requested, available);
            if (!selected)
            {
                // The proc still consumed its roll; no new action is issued.
                Log(Debug::Verbose) << "M15 Counter resource unavailable: actor=" << key.serialize()
                    << " requested=" << requested;
                return true;
            }
            const auto find = [&](const auto& catalog) {
                return std::find_if(catalog.begin(), catalog.end(), [&](const auto& entry) {
                    return entry.mNativeGroup == *selected;
                });
            };
            const auto bodyEntry = find(bodyCatalog);
            // Original may play one view while retaining the other's old slot.
            // That partial ownership needs a separate representation.
            if (bodyEntry == bodyCatalog.end()) return false;
            const auto resources = [](const auto& entry) {
                std::vector<std::string_view> result;
                for (const auto& group : entry.mGroups) result.push_back(group);
                return result;
            };
            const auto bodyNames = resources(*bodyEntry);
            auto random = deltas.mRandomTransition;
            const auto randomState = random ? random->mNextState : MWMechanics::combatService(gameWorld)->combatRandomState();
            std::size_t bodyIndex = 0, firstIndex = 0;
            std::uint32_t draws = 0, nextRandomState = randomState;
            std::string firstGroup;
            if (player)
            {
                const auto& firstCatalog = first->getNativeCounterCatalog();
                const auto firstEntry = find(firstCatalog);
                if (firstEntry == firstCatalog.end()) return false;
                const auto firstNames = resources(*firstEntry);
                const auto collection = [](std::size_t count) {
                    return count == 1 ? ESM4::NativeSequenceCollection::Single : ESM4::NativeSequenceCollection::Multiple;
                };
                const auto selection = ESM4::selectNativePlayerReactionResources(gameWorld.isFirstPerson(),
                    {collection(bodyNames.size()), bodyNames}, {collection(firstNames.size()), firstNames}, randomState);
                bodyIndex = selection.mBodyIndex; firstIndex = selection.mFirstPersonIndex; draws = selection.mDraws;
                firstGroup = firstEntry->mGroups[firstIndex];
                nextRandomState = selection.mNextState;
            }
            else
            {
                const auto collection = bodyNames.size() == 1 ? ESM4::NativeSequenceCollection::Single
                    : ESM4::NativeSequenceCollection::Multiple;
                const auto count = static_cast<std::uint32_t>(bodyNames.size());
                const auto preflight = ESM4::selectNativeSequenceVariant(collection, count, 255, randomState);
                const auto playback = ESM4::selectNativeSequenceVariant(collection, count, 255, preflight.mNextState);
                bodyIndex = playback.mIndex; draws = preflight.mDraws + playback.mDraws;
                nextRandomState = playback.mNextState;
            }
            if (draws) random = MWMechanics::combatService(gameWorld)->prepareCombatRandom((random ? random->mDraws : 0) + draws);
            if ((random ? random->mNextState : randomState) != nextRandomState) return false;
            const auto prepareView = [&](MWRender::Animation& view, const std::string& group,
                                         const MWMechanics::OblivionMeleeSlot3Source& old,
                                         std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, false);
                const auto* source = view.getControllerSequenceMetadata(group);
                if (!source || source->mCycleType != 2 || source->mWeight != 1)
                    throw std::invalid_argument("unsupported Counter controller metadata");
                std::vector<ESM4::MeleeTextKey> raw;
                for (const auto& [time, text] : source->mTextKeys) raw.push_back({time, text});
                const auto keys = ESM4::counterMeleeKeyTimes(raw);
                if (keys.mMatchedCount != 3) throw std::invalid_argument("Counter requires Start/Attack/End keys");
                (void)ESM4::advancePowerMeleePhase(ESM4::PowerMeleePhase::Start, 0, 0, keys.mTimes);
                ESM4::RuntimeMeleeStrike incoming{1, ESM4::MeleeStrikeKind::Counter, weaponBase, group};
                incoming.mSequenceTiming.emplace();
                incoming.mPowerPhase = ESM4::PowerMeleePhase::Start;
                if (old && !old.mInactive)
                {
                    if (!old.mTiming || !old.mTiming->mOffset || old.mTiming->mEasing || old.mPose || old.mGroup == group)
                        throw std::invalid_argument("Counter source requires reviewed steady crossfade ownership");
                    const auto prior = MWMechanics::captureOblivionMeleeSequenceMetadata(view, old.mGroup, false);
                    const float duration
                        = std::max(0.f, ESM4::meleeBlendDuration(prior.mBlendFrames, metadata.mBlendFrames));
                    incoming.mSequenceTiming->mEasing = duration > 0;
                    incoming.mSequenceTiming->mEaseEnd = duration;
                    if (duration > 0) outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mCause,
                        std::string(old.mGroup), old.mAnimationTime, *old.mTiming, {duration, {}}};
                }
                // Original5F4E10/474530 enters state1 immediately if slot3 is empty.
                incoming.validate();
                return incoming;
            };
            MWMechanics::OblivionMeleeStrikeViews views;
            views.mBody = prepareView(*animation, bodyEntry->mGroups[bodyIndex],
                MWMechanics::oblivionMeleeSlot3Source(previous), views.mBodyOutgoing);
            if (player)
            {
                const float clock = previous && previous->mFirstPerson ? previous->mFirstPerson->mClock
                    : MWMechanics::combatService(gameWorld)->animationClock(key);
                auto mirror = prepareView(*first, firstGroup,
                    MWMechanics::oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                    views.mFirstPersonOutgoing);
                views.mFirstPerson = ESM4::RuntimeFirstPersonMeleeState{clock, {}, std::move(mirror)};
            }
            deltas.mVictimCounter = std::move(views);
            deltas.mRandomTransition = random;
            return true;
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 Counter resources rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::Game::beginHeldBlock(World& gameWorld, const Ptr& actor, std::string_view group)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || group.empty()) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        if (!animation) return false;
        auto* first = player ? animation->getPlaybackPeer() : nullptr;
        if (player && !first) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        if (!root || (first && !firstRoot)) return false;
        const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        const float clock = MWMechanics::combatService(gameWorld)->animationClock(key);
        const float firstClock = state && state->mFirstPerson ? state->mFirstPerson->mClock : clock;
        try
        {
            const auto prepare = [&](MWRender::Animation& view, float time, bool pose) {
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, false);
                const auto* source = view.getControllerSequenceMetadata(group);
                if (!source || source->mWeight != 1 || metadata.mCycle != ESM4::MeleeSequenceCycle::Loop)
                    throw std::invalid_argument("held activation requires a unit-weight cyclic BlockIdle");
                MWMechanics::OblivionHeldBlockActivation result;
                result.mSource = {std::string(group), source->mSequenceName, time, metadata.mTimelineBegin,
                    metadata.mFrequency, metadata.mBegin, metadata.mEnd, metadata.mTimelineBegin,
                    metadata.mTimelineEnd, metadata.mCycle, metadata.mBlendFrames};
                if (pose)
                {
                    result.mDuration = ESM4::meleeBlendDuration({}, metadata.mBlendFrames);
                    result.mPose = view.captureNativeSequencePose(group, 0);
                }
                result.validate();
                return result;
            };
            const bool firstActive = player && gameWorld.isFirstPerson();
            std::optional<MWMechanics::OblivionHeldBlockActivation> body, mirror;
            if (!firstActive) body = prepare(*animation, clock,
                player || gameWorld.mRendering->nativeReactionIntersectsFrustum(*animation));
            if (player) mirror = prepare(*first, firstClock, true);
            if (static_cast<const World&>(gameWorld).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return MWMechanics::combatService(gameWorld)->activateHeldBlock(key, firstActive, body, mirror);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held activation rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::Game::releaseHeldBlock(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty()) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        if (!state || MWMechanics::combatService(gameWorld)->getProcessAction(key) != ESM4::ProcessAction::Block)
            return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        auto* first = animation && player ? animation->getPlaybackPeer() : nullptr;
        if (!animation || (player && (!first || !state->mFirstPerson))) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        const bool firstActive = player && gameWorld.isFirstPerson();
        const auto& active = firstActive ? state->mFirstPerson->mHeldBlocks : state->mHeldBlocks;
        const auto held = std::find_if(active.begin(), active.end(), [](const auto& entry) { return entry.resident(); });
        if (held == active.end() || held->mSequenceTiming.mEasing) return false;
        try
        {
            std::vector<MWMechanics::OblivionMeleeSequenceMetadata> sources;
            const auto append = [&](MWRender::Animation& view, const auto& cache, bool mirror) {
                for (const auto& entry : cache)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = mirror;
                        sources.push_back(source);
                    }
            };
            append(*animation, state->mHeldBlocks, false);
            if (state->mFirstPerson) append(*first, state->mFirstPerson->mHeldBlocks, true);
            const auto source = std::find_if(sources.begin(), sources.end(), [&](const auto& entry) {
                return entry.mFirstPerson == firstActive && Misc::StringUtils::ciEqual(entry.mGroup, held->mAnimationGroup);
            });
            if (source == sources.end()) return false;
            const float duration = ESM4::meleeBlendDuration({}, source->mBlendFrames);
            if (static_cast<const World&>(gameWorld).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return MWMechanics::combatService(gameWorld)->releaseHeldBlock(key, firstActive, duration, sources);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held release rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::Game::cancelHeldBlock(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty()) return false;
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        if (!state) return true;
        const auto resident = [](const auto& cache) {
            return std::any_of(cache.begin(), cache.end(), [](const auto& entry) { return entry.resident(); });
        };
        if (!resident(state->mHeldBlocks) && (!state->mFirstPerson || !resident(state->mFirstPerson->mHeldBlocks))) return true;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        if (!animation) return false;
        auto* first = animation->getPlaybackPeer();
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        try
        {
            std::vector<MWMechanics::OblivionMeleeSequenceMetadata> sources;
            const auto append = [&](MWRender::Animation& view, const auto& cache, bool mirror) {
                for (const auto& entry : cache)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = mirror;
                        sources.push_back(source);
                    }
            };
            append(*animation, state->mHeldBlocks, false);
            if (state->mFirstPerson && resident(state->mFirstPerson->mHeldBlocks))
            {
                if (!first) return false;
                append(*first, state->mFirstPerson->mHeldBlocks, true);
            }
            if (static_cast<const World&>(gameWorld).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return MWMechanics::combatService(gameWorld)->cancelResidentHeldBlocks(key, sources);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held cancellation rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::Game::releaseCounterBlock(World& gameWorld, const Ptr& actor, std::string_view heldGroup)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || heldGroup.empty()) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        if (!state || !state->mStrike || state->mStrike->mKind != ESM4::MeleeStrikeKind::Counter
            || !state->mStrike->mContactCommitted
            || MWMechanics::combatService(gameWorld)->getProcessAction(key) != ESM4::ProcessAction::Block)
            return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        if (!animation) return false;
        auto* first = player ? animation->getPlaybackPeer() : nullptr;
        if (player && (!first || !state->mFirstPerson || !state->mFirstPerson->mStrike)) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        const auto cause = state->mStrike->mActionId;
        try
        {
            const auto sample = [&](MWRender::Animation& view, float clock) {
                if (!view.getInfo(heldGroup) || !view.isPlaying(heldGroup))
                    throw std::invalid_argument("Counter release requires a resident steady BlockIdle");
                const auto* authored = view.getControllerSequenceMetadata(heldGroup);
                if (!authored || authored->mWeight != 1)
                    throw std::invalid_argument("unsupported Counter held-source weight");
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, heldGroup, false);
                MWMechanics::OblivionMeleeSlot1Source result{std::string(heldGroup), authored->mSequenceName,
                    clock, view.getCurrentTime(heldGroup), metadata.mFrequency, metadata.mBegin, metadata.mEnd,
                    metadata.mTimelineBegin, metadata.mTimelineEnd, metadata.mCycle, metadata.mBlendFrames};
                result.validate();
                return result;
            };
            const auto body = sample(*animation, MWMechanics::combatService(gameWorld)->animationClock(key));
            std::optional<MWMechanics::OblivionMeleeSlot1Source> mirror;
            if (player) mirror = sample(*first, state->mFirstPerson->mClock);
            const bool firstActive = player && gameWorld.isFirstPerson();
            // Original5F4AE0 uses the active view's unsigned blend-frame byte,
            // or the reviewed fAnimationDefaultBlend:General INI default .1.
            const auto frames = firstActive ? mirror->mBlendFrames : body.mBlendFrames;
            const float duration = ESM4::meleeBlendDuration({}, frames);
            std::optional<ESM4::RuntimeRetiringMeleeSequence> bodyHeld, firstHeld;
            if (!firstActive) bodyHeld = body.retire(cause, duration);
            if (player) firstHeld = mirror->retire(cause, duration);
            if (static_cast<const World&>(gameWorld).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot))
                return false;
            return MWMechanics::combatService(gameWorld)->releaseCounterBlock(key, firstActive, bodyHeld, firstHeld);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 Counter block release rejected: actor=" << key.serialize()
                                << " reason=" << error.what();
            return false;
        }
    }

    bool World::Game::prepareContactReaction(World& gameWorld, std::uint64_t id, const Ptr& actor,
        ESM4::MeleeReactionKind kind, bool attacking, MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        auto& requested = attacking ? deltas.mAttackerReaction : deltas.mVictimReaction;
        auto& retiring = attacking ? deltas.mAttackerRetiringSequence : deltas.mVictimRetiringSequence;
        auto& firstPerson = attacking ? deltas.mAttackerFirstPerson : deltas.mVictimFirstPerson;
        auto& slot0 = attacking ? deltas.mAttackerSlot0Source : deltas.mVictimSlot0Source;
        auto& firstSlot0 = attacking ? deltas.mAttackerFirstPersonSlot0Source : deltas.mVictimFirstPersonSlot0Source;
        if (kind != ESM4::MeleeReactionKind::BlockHit && kind != ESM4::MeleeReactionKind::Recoil
            && kind != ESM4::MeleeReactionKind::Stagger) return false;
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty()) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if ((!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            || requested || retiring || firstPerson || slot0 || firstSlot0)
            return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
        // Native group resolution can fail without suppressing the numerical
        // block consequence. A rendererless world has no live AnimData.
        if (!animation) return true;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!values || !life) return false;
        if (values->mProcess != ESM4::ActorValueProcess::Active || !values->mProcessAction
            || values->mProcessAction == ESM4::ProcessAction::Stagger || life->mPhase != ESM4::ActorLifePhase::Alive)
            return true;
        try
        {
            // The reference persistence helper intentionally admits only
            // non-player native actors. Player uses the same live draw state
            // as its input/controller path after contact authority validation.
            const bool weaponDrawn = player
                ? actor.getClass().getCreatureStats(actor).getDrawState() == MWMechanics::DrawState::Weapon
                : MWWorld::Game::captureActorDrawState(gameWorld, actor) == ESM4::ActorDrawState::Weapon;
            if (!weaponDrawn && kind != ESM4::MeleeReactionKind::Stagger) return false;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            ESM4::NativeNpcBlockHitGroupInput groupInput;
            groupInput.mWeaponDrawn115 = weaponDrawn;
            const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            // Disarm can equip a spare before the incoming reaction. Breakage
            // still projects an empty slot; both queries remain read-only.
            const bool removed = right != inventory.end()
                && (std::any_of(deltas.mDisarms.begin(), deltas.mDisarms.end(),
                        [&](const auto& request) { return request.mOwner == actor && request.mItem == *right; })
                    || std::any_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(),
                        [&](const auto& change) {
                            return change.mOwner == actor && change.mItem == *right
                                && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None;
                        }));
            Ptr projectedRight = !removed && right != inventory.end() ? *right : Ptr{};
            if (removed && std::any_of(deltas.mDisarms.begin(), deltas.mDisarms.end(),
                    [&](const auto& request) { return request.mOwner == actor; }))
                projectedRight = MWMechanics::selectOblivionDisarmReplacement(gameWorld, actor, *right);
            if (!projectedRight.isEmpty() && projectedRight.getType() == ESM::REC_WEAP)
            {
                const auto item = OblivionProfileServices::nativeItemId(gameWorld.mStore, projectedRight.getCellRef().getRefId());
                const auto* form = item.getIf<ESM::FormId>();
                const auto* weapon = form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
                if (!weapon || weapon->mData.type > ESM4::WeaponType::Bow) return false;
                groupInput.mWeaponType = static_cast<std::uint8_t>(weapon->mData.type);
            }
            // Original5E57CA overrides only BlockIdle/BlockHit for a shield.
            if (const auto left = inventory.getSlot(InventoryStore::Slot_CarriedLeft);
                kind == ESM4::MeleeReactionKind::BlockHit && left != inventory.end() && left->getType() == ESM::REC_ARMO)
                groupInput.mShield = true;
            groupInput.mMovementFlags
                = static_cast<std::uint16_t>((gameWorld.isSwimming(actor) ? ESM4::SequenceGroup::SwimFlag : 0)
                    | (gameWorld.isFlying(actor) ? ESM4::SequenceGroup::FlyFlag : 0)
                    | (actor.getClass().getCreatureStats(actor).getStance(MWMechanics::CreatureStats::Stance_Sneak)
                            ? ESM4::SequenceGroup::SneakFlag
                            : 0));
            const auto& catalog = animation->getNativeReactionCatalog();
            std::vector<std::uint16_t> available;
            for (const auto& entry : catalog) available.push_back(entry.mNativeGroup);
            const auto prepareStaggerView = [&](MWRender::Animation& view, const std::string& group, float clock,
                                                 std::optional<MWMechanics::OblivionMeleeSlot0Source>& adopted,
                                                 std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                const auto incoming = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, true);
                const auto* destination = view.getControllerSequenceMetadata(group);
                if (!destination || destination->mWeight != 1)
                    throw std::invalid_argument("unsupported Stagger destination weight");
                if (const auto old = view.nativeLocomotionSource())
                {
                    const auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, old->mGroup, false);
                    const auto* authored = view.getControllerSequenceMetadata(old->mGroup);
                    if (!authored) throw std::invalid_argument("Stagger source lost its metadata");
                    adopted = MWMechanics::OblivionMeleeSlot0Source{old->mGroup, authored->mSequenceName,
                        clock, old->mTime, source.mFrequency, source.mBegin, source.mEnd,
                        source.mTimelineBegin, source.mTimelineEnd, source.mCycle, source.mBlendFrames};
                    adopted->validate();
                }
                // Original474530 activates immediately when slot0 is empty;
                // a steady source takes the ordinary NI crossfade instead.
                const float duration = adopted
                    ? ESM4::meleeBlendDuration(adopted->mBlendFrames, incoming.mBlendFrames) : 0.f;
                ESM4::RuntimeMeleeReaction result{id, ESM4::MeleeReactionKind::Stagger, group};
                result.mSequenceTiming.mEasing = duration > 0;
                result.mSequenceTiming.mEaseEnd = duration;
                if (adopted) outgoing = adopted->retire(id, duration);
                result.validate();
                return result;
            };
            if (player)
            {
                auto* first = animation->getPlaybackPeer();
                if (!first) return false;
                const auto& firstCatalog = first->getNativeReactionCatalog();
                const auto& activeCatalog = gameWorld.isFirstPerson() ? firstCatalog : catalog;
                std::vector<std::uint16_t> activeAvailable;
                for (const auto& item : activeCatalog) activeAvailable.push_back(item.mNativeGroup);
                const auto selected = ESM4::resolveNativeReactionSequenceGroup(
                    reactionGroup(groupInput, kind), activeAvailable);
                if (!selected) return true;
                const auto find = [&](const auto& resources) {
                    return std::find_if(resources.begin(), resources.end(), [&](const auto& item) {
                        return item.mNativeGroup == *selected;
                    });
                };
                const auto bodyEntry = find(catalog), firstEntry = find(firstCatalog);
                // A different body fallback or absent mirror needs the native
                // failed-playback contract, not an invented paired owner.
                if (bodyEntry == catalog.end()) return false;
                if (firstEntry == firstCatalog.end())
                    return kind == ESM4::MeleeReactionKind::BlockHit;
                const auto resources = [](const auto& entry) {
                    std::vector<std::string_view> names;
                    for (const auto& name : entry.mGroups) names.push_back(name);
                    return names;
                };
                const auto bodyNames = resources(*bodyEntry), firstNames = resources(*firstEntry);
                const auto collection = [](std::size_t count) {
                    return count == 1 ? ESM4::NativeSequenceCollection::Single : ESM4::NativeSequenceCollection::Multiple;
                };
                auto random = deltas.mRandomTransition;
                const auto selection = ESM4::selectNativePlayerReactionResources(gameWorld.isFirstPerson(),
                    {collection(bodyNames.size()), bodyNames}, {collection(firstNames.size()), firstNames},
                    random ? random->mNextState : MWMechanics::combatService(gameWorld)->combatRandomState());
                if (selection.mDraws)
                {
                    random = MWMechanics::combatService(gameWorld)->prepareCombatRandom((random ? random->mDraws : 0) + selection.mDraws);
                    if (random->mNextState != selection.mNextState) return false;
                }
                const auto* previous = MWMechanics::combatService(gameWorld)->findMeleeState(key);
                if (previous && previous->mStrike && (!previous->mFirstPerson || !previous->mFirstPerson->mStrike))
                    return false; // The old save did not retain first-person strike history.
                if (previous && ((previous->mReaction
                        && previous->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)
                    || (previous->mFirstPerson && previous->mFirstPerson->mReaction
                        && previous->mFirstPerson->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)))
                    return false;
                const auto prepareView = [&](MWRender::Animation& view, const std::string& group,
                                             const MWMechanics::OblivionMeleeSlot3Source& old,
                                             std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                    const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, true);
                    const auto* source = view.getControllerSequenceMetadata(group);
                    if (!source || source->mWeight != 1 || (old && !old.mTiming))
                        throw std::invalid_argument("unsupported paired Player reaction source");
                    std::optional<std::uint8_t> priorFrames;
                    if (old && !old.mInactive)
                        priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                            view, old.mGroup, false).mBlendFrames;
                    const float duration = ESM4::meleeBlendDuration(priorFrames, metadata.mBlendFrames);
                    if (duration <= 0)
                        throw std::invalid_argument("paired Player reaction zero blend is not admitted");
                    ESM4::RuntimeMeleeReaction incoming{id, kind, group};
                    incoming.mSequenceTiming.mEasing = true;
                    incoming.mSequenceTiming.mEaseEnd = duration;
                    if (old.mTiming && !old.mInactive && !old.mTiming->mEasing && !old.mPose && old.mGroup != group)
                    {
                        if (!old.mTiming->mOffset)
                            throw std::invalid_argument("paired Player outgoing source has no manager history");
                        outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mCause, std::string(old.mGroup),
                            old.mAnimationTime, *old.mTiming, {duration, {}}};
                    }
                    else
                    {
                        incoming.mPoseSnapshot = view.captureNativeSequencePose(group, 0);
                        if (!incoming.mPoseSnapshot) throw std::invalid_argument("paired Player reaction has no pose");
                        incoming.mSequenceTiming.mOffset = 0.f;
                    }
                    incoming.validate();
                    return incoming;
                };
                std::optional<ESM4::RuntimeRetiringMeleeSequence> bodyOutgoing, firstOutgoing;
                std::optional<MWMechanics::OblivionMeleeSlot0Source> bodyAdopted, firstAdopted;
                const float clock = previous && previous->mFirstPerson ? previous->mFirstPerson->mClock
                    : MWMechanics::combatService(gameWorld)->animationClock(key);
                auto body = kind == ESM4::MeleeReactionKind::Stagger
                    ? prepareStaggerView(*animation, bodyEntry->mGroups[selection.mBodyIndex],
                        MWMechanics::combatService(gameWorld)->animationClock(key), bodyAdopted, bodyOutgoing)
                    : prepareView(*animation, bodyEntry->mGroups[selection.mBodyIndex],
                        MWMechanics::oblivionMeleeSlot3Source(previous), bodyOutgoing);
                auto mirror = kind == ESM4::MeleeReactionKind::Stagger
                    ? prepareStaggerView(*first, firstEntry->mGroups[selection.mFirstPersonIndex],
                        clock, firstAdopted, firstOutgoing)
                    : prepareView(*first, firstEntry->mGroups[selection.mFirstPersonIndex],
                        MWMechanics::oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                        firstOutgoing);
                ESM4::RuntimeFirstPersonMeleeState firstState{clock, std::move(mirror)};
                if (firstOutgoing) firstState.mRetiringSequences.push_back(*firstOutgoing);
                Log(Debug::Verbose) << "M15 Player reaction resources selected: actor=" << key.serialize()
                    << " cause=" << id << " kind=" << static_cast<unsigned>(kind) << " native_group=" << *selected
                    << " body_group=" << body.mAnimationGroup << " first_group=" << firstState.mReaction->mAnimationGroup
                    << " selection_draws=" << selection.mDraws << " first_matched=" << selection.mFirstPersonMatched;
                if (kind == ESM4::MeleeReactionKind::BlockHit)
                {
                    Log(Debug::Verbose) << "M15 Player block resource selected: actor=" << key.serialize()
                        << " cause=" << id << " native_group=" << *selected << " group=" << body.mAnimationGroup
                        << " selection_draws=" << selection.mDraws << " variant=" << selection.mBodyIndex;
                    Log(Debug::Verbose) << "M15 Player first-person block resource selected: actor=" << key.serialize()
                        << " cause=" << id << " native_group=" << *selected
                        << " group=" << firstState.mReaction->mAnimationGroup
                        << " previous_cause=" << (previous && previous->mReaction ? previous->mReaction->mContactId : 0)
                        << " previous_first_cause=" << (previous && previous->mFirstPerson
                            && previous->mFirstPerson->mReaction ? previous->mFirstPerson->mReaction->mContactId : 0);
                }
                requested = std::move(body);
                retiring = std::move(bodyOutgoing);
                firstPerson = std::move(firstState);
                slot0 = std::move(bodyAdopted);
                firstSlot0 = std::move(firstAdopted);
                deltas.mRandomTransition = random;
                return true;
            }
            const auto selected = ESM4::resolveNativeReactionSequenceGroup(
                reactionGroup(groupInput, kind), available);
            if (!selected) return true;
            const auto entry = std::find_if(catalog.begin(), catalog.end(), [&](const auto& candidate) {
                return candidate.mNativeGroup == *selected;
            });
            if (entry == catalog.end() || entry->mGroups.empty()
                || entry->mGroups.size() > std::numeric_limits<std::int32_t>::max()) return false;
            // NPC BlockHit retains its established Single path.
            // Recoil's static catalog has native insertion order: a second
            // resource promotes the freshly constructed cache to Multiple.
            if (kind == ESM4::MeleeReactionKind::BlockHit && entry->mGroups.size() != 1) return false;
            auto random = deltas.mRandomTransition;
            const auto randomState = random ? random->mNextState : MWMechanics::combatService(gameWorld)->combatRandomState();
            const auto collection = entry->mGroups.size() == 1 ? ESM4::NativeSequenceCollection::Single
                : ESM4::NativeSequenceCollection::Multiple;
            const auto count = static_cast<std::uint32_t>(entry->mGroups.size());
            // Actual5E5690/470D20 samples the collection during preflight;
            // 477B60/476260 samples it again for playback. The first index is
            // discarded, but both draws follow this contact's armor-wear RNG.
            const auto preflight = ESM4::selectNativeSequenceVariant(collection, count, 255, randomState);
            const auto playback = ESM4::selectNativeSequenceVariant(collection, count, 255, preflight.mNextState);
            const auto extraDraws = preflight.mDraws + playback.mDraws;
            if (extraDraws)
            {
                const auto draws = (random ? random->mDraws : 0) + extraDraws;
                random = MWMechanics::combatService(gameWorld)->prepareCombatRandom(draws);
                if (random->mNextState != playback.mNextState) return false;
            }
            const std::string group = entry->mGroups[playback.mIndex];
            Log(Debug::Verbose) << (kind == ESM4::MeleeReactionKind::Stagger
                    ? (actor.getType() == ESM::REC_CREA4 ? "M15 Creature Stagger resource selected: actor="
                                                       : "M15 NPC Stagger resource selected: actor=")
                    : kind == ESM4::MeleeReactionKind::Recoil
                        ? (actor.getType() == ESM::REC_CREA4 ? "M15 Creature recoil resource selected: actor="
                                                          : "M15 NPC recoil resource selected: actor=")
                    : player ? "M15 Player block resource selected: actor=" : "M15 NPC block resource selected: actor=")
                                << key.serialize() << " cause=" << id << " native_group=" << *selected
                                << " group=" << group << " selection_draws=" << extraDraws
                                << " variant=" << playback.mIndex;
            if (kind == ESM4::MeleeReactionKind::Stagger)
            {
                std::optional<MWMechanics::OblivionMeleeSlot0Source> adopted;
                std::optional<ESM4::RuntimeRetiringMeleeSequence> outgoing;
                auto result = prepareStaggerView(*animation, group, MWMechanics::combatService(gameWorld)->animationClock(key), adopted, outgoing);
                requested = std::move(result);
                retiring = std::move(outgoing);
                slot0 = std::move(adopted);
                deltas.mRandomTransition = random;
                return true;
            }
            const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(*animation, group, true);
            const auto* source = animation->getControllerSequenceMetadata(group);
            if (!source || source->mWeight != 1) return false;
            ESM4::RuntimeMeleeReaction reaction{id, kind, group};
            const auto* previous = MWMechanics::combatService(gameWorld)->findMeleeState(key);
            if (previous && std::any_of(previous->mRetiringSequences.begin(), previous->mRetiringSequences.end(),
                    [&](const auto& sequence) { return sequence.mAnimationGroup == group; }))
                return false;
            if (previous && previous->mReaction && previous->mReaction->mKind == reaction.mKind
                && previous->mReaction->mAnimationGroup == group)
            {
                // Original same-cached clamp restart owns one object and no
                // outgoing duplicate, even when its previous use is retiring.
                reaction.validate();
                requested = std::move(reaction);
                deltas.mRandomTransition = random;
                return true;
            }
            std::optional<ESM4::RuntimeRetiringMeleeSequence> outgoing;
            std::optional<std::uint8_t> priorFrames;
            if (previous && previous->mReaction)
            {
                const auto& old = *previous->mReaction;
                if (old.mKind == ESM4::MeleeReactionKind::Stagger || !old.mStarted || old.mInactive
                    || old.mRetirement || old.mPoseSnapshot || old.mSequenceTiming.mEasing
                    || !old.mSequenceTiming.mOffset || !old.mSequenceTiming.mLastInput)
                    return false;
                priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                    *animation, old.mAnimationGroup, false).mBlendFrames;
                outgoing = ESM4::RuntimeRetiringMeleeSequence{
                    old.mContactId, old.mAnimationGroup, old.mAnimationTime, old.mSequenceTiming, {}};
            }
            else if (previous && previous->mStrike)
            {
                const auto& old = *previous->mStrike;
                if (!old.mSequenceTiming && old.mAnimationTime != 0) return false;
                priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                    *animation, old.mAnimationGroup, false).mBlendFrames;
                outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mActionId, old.mAnimationGroup,
                    old.mAnimationTime, old.mSequenceTiming.value_or(ESM4::MeleeSequenceTiming{}), {}};
                outgoing->mSequenceTiming.mEasing = false;
            }
            const float duration = ESM4::meleeBlendDuration(priorFrames, metadata.mBlendFrames);
            if (outgoing)
            {
                outgoing->mRetirement.mDuration = duration;
                outgoing->validate();
                reaction.mSequenceTiming.mEasing = true;
                reaction.mSequenceTiming.mEaseEnd = duration;
            }
            else if (gameWorld.mRendering->nativeReactionIntersectsFrustum(*animation))
            {
                reaction.mPoseSnapshot = animation->captureNativeSequencePose(group, 0);
                if (!reaction.mPoseSnapshot) return false;
                reaction.mSequenceTiming.mEasing = true;
                reaction.mSequenceTiming.mOffset = 0.f;
                reaction.mSequenceTiming.mEaseEnd = duration;
            }
            reaction.validate();
            requested = std::move(reaction);
            retiring = std::move(outgoing);
            deltas.mRandomTransition = random;
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Verbose) << "M15 contact reaction preparation rejected: actor=" << key.serialize()
                                << " reason=" << error.what();
            return false;
        }
    }

    struct World::Game::PreparedOblivionPhysicalContact::Data
    {
        struct ReactionBinding
        {
            Ptr mActor;
            osg::ref_ptr<const MWRender::Animation> mAnimation;
            osg::ref_ptr<const osg::Group> mRoot;
            bool mFirstPerson = false;
            bool isValid(const World& world) const noexcept
            {
                const auto* current = world.getAnimation(mActor);
                if (current && mFirstPerson) current = current->getPlaybackPeer();
                return current == mAnimation.get() && current->getObjectRoot() == mRoot.get();
            }
        };
        World* mWorld;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mGeneration;
        MWMechanics::OblivionCombatService* mCombat;
        Player* mPlayer;
        MWPhysics::PhysicsSystem* mPhysics;
        Scene* mScene;
        bool mGodMode;
        unsigned mRandomDraws = 0;
        std::uint64_t mId = 0;
        Ptr mAttacker, mVictim;
        bool mCommitted = false, mCanContinue = false, mSuppressBlockHit = false;
        bool mCounterSelected = false, mCounterPrepared = false;
        bool mSidePowerDisarmed = false;
        std::shared_ptr<MWMechanics::OblivionCombatService::PreparedPhysicalContact> mContact;
        std::vector<std::unique_ptr<PreparedOblivionEquipmentNotification>> mNotifications;
        bool mHasCharacterGenerationChange = false;
        std::optional<ESM4::CharacterGenerationState> mCharacterGenerationBefore, mCharacterGenerationAfter;
        std::optional<std::string> mContractedDisease;
        std::unique_ptr<PreparedEquippedWeaponDrops> mDrops;
        std::optional<WorldModel::RegistryGuard> mRegistry;
        std::vector<ReactionBinding> mReactionBindings;
        std::optional<bool> mEquipmentFirstPerson;
        std::vector<MWMechanics::OblivionPhysicalDisarm> mResolvedDisarms;
    };

    World::Game::PreparedOblivionPhysicalContact::PreparedOblivionPhysicalContact(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::Game::PreparedOblivionPhysicalContact::~PreparedOblivionPhysicalContact() = default;

    unsigned World::Game::PreparedOblivionPhysicalContact::randomDraws() const noexcept
    {
        return mData ? mData->mRandomDraws : 0;
    }

    bool World::Game::PreparedOblivionPhysicalContact::isValid() const noexcept
    {
        if (!mData || mData->mIdentity.expired() || !mData->mRegistry->isValid()
            || !mData->mContact->isValid()
            || std::any_of(mData->mNotifications.begin(), mData->mNotifications.end(),
                [](const auto& notification) { return !notification->isValid(); })
            || std::any_of(mData->mReactionBindings.begin(), mData->mReactionBindings.end(),
                [&](const auto& binding) { return !binding.isValid(*mData->mWorld); })
            || (mData->mDrops && !mData->mDrops->isValid())) return false;
        const auto& world = *mData->mWorld;
        return world.mClearGeneration == mData->mGeneration
            && MWMechanics::combatService(world) == mData->mCombat && world.mPlayer.get() == mData->mPlayer
            && world.mPhysics.get() == mData->mPhysics && world.mWorldScene.get() == mData->mScene
            && world.getGodModeState() == mData->mGodMode
            && (!mData->mHasCharacterGenerationChange
                || Oblivion::playerState(*mData->mPlayer).getCharacterGenerationState() == mData->mCharacterGenerationBefore)
            && (!mData->mEquipmentFirstPerson || world.isFirstPerson() == *mData->mEquipmentFirstPerson)
            && (!world.mRetainedSimulation || world.mRetainedSimulation->mDetached);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact>
    World::Game::PreparedOblivionPhysicalContact::prepareContinuation(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()) return nullptr;
        auto& world = *mData->mWorld;
        if (world.mClearGeneration != mData->mGeneration
            || MWMechanics::combatService(world) != mData->mCombat || world.mPlayer.get() != mData->mPlayer
            || world.mPhysics.get() != mData->mPhysics || world.mWorldScene.get() != mData->mScene)
            return nullptr;
        return MWWorld::Game::preparePhysicalContactImpl(world, mData->mId, mData->mAttacker, mData->mVictim,
            deltas, blockHit, attackerRecoil, this);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact>
    World::Game::PreparedOblivionPhysicalContact::prepareDefaultParalysisContinuation(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        return prepareDefaultParalysis(deltas, blockHit, attackerRecoil, false);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact>
    World::Game::PreparedOblivionPhysicalContact::prepareDefaultParalysisBeforeSpeech()
    {
        return prepareDefaultParalysis({}, false, false, true);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact>
    World::Game::PreparedOblivionPhysicalContact::preparePhysicalKnockdownBeforeSpeech(float force)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()
            || !mData->mContact->preSpeechPhysicalHitAvailable()) return nullptr;
        auto& world = *mData->mWorld;
        const auto& position = mData->mAttacker.getRefData().getPosition();
        MWMechanics::OblivionPhysicalContactDeltas effect;
        effect.mVictimPhysicalHit = ESM4::RuntimePhysicalHit{mData->mId,
            {position.pos[0], position.pos[1], position.pos[2]}, force, world.getTimeStamp().getHour(), false};
        return MWWorld::Game::preparePhysicalContactImpl(world, mData->mId, mData->mAttacker, mData->mVictim,
            effect, false, false, this, false, true);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact>
    World::Game::PreparedOblivionPhysicalContact::prepareDefaultParalysis(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil, bool beforeSpeech)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()
            || !(beforeSpeech ? mData->mContact->preSpeechParalysisAvailable()
                              : mData->mContact->continuationAvailable())) return nullptr;
        auto& world = *mData->mWorld;
        if (world.mClearGeneration != mData->mGeneration
            || MWMechanics::combatService(world) != mData->mCombat || world.mPlayer.get() != mData->mPlayer
            || world.mPhysics.get() != mData->mPhysics || world.mWorldScene.get() != mData->mScene)
            return nullptr;
        if (deltas.mVictimDefaultParalysisPower)
            throw std::invalid_argument("World default paralysis resolves its own caster power");
        const auto& victim = mData->mVictim;
        const bool player = victim == world.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : victim.getCellRef().getFormKey();
        const auto* values = mData->mCombat->findActorValues(key);
        const auto* life = mData->mCombat->findActorLife(key);
        if (!values || !life) return nullptr;
        if (!player) (void)mData->mCombat->getNonPlayerValue(victim, ESM4::AV::Health);
        if (!supportsOblivionDefaultCombatParalysis(world.mStore)) return nullptr;
        float power = 1.f;
        if (life->mPhase == ESM4::ActorLifePhase::Alive
            && (player || values->mProcess == ESM4::ActorValueProcess::Active)
            && !(player && world.getGodModeState()))
        {
            power = MWMechanics::oblivionCombatSpellPower(world, victim);
            if (power < 0.f) return nullptr; // Outside the fixed owner's supported duration domain.
        }
        // Known life/process/god-mode rejection still consumes the same tail
        // once on commit, without consulting unreachable caster-power inputs.
        auto resolved = deltas;
        resolved.mVictimDefaultParalysisPower = power;
        return MWWorld::Game::preparePhysicalContactImpl(world, mData->mId, mData->mAttacker, victim,
            resolved, blockHit, attackerRecoil, this, beforeSpeech);
    }

    bool World::Game::PreparedOblivionPhysicalContact::commit()
    {
        if (!isValid()) return false;
        const auto publish = [](void* context) noexcept {
            auto& data = *static_cast<PreparedOblivionPhysicalContact*>(context)->mData;
            if (!data.mContact->commit()) std::terminate();
            if (data.mHasCharacterGenerationChange)
                Oblivion::playerState(*data.mPlayer).swapCharacterGenerationState(data.mCharacterGenerationAfter);
            for (auto& notification : data.mNotifications)
                if (!notification->commit()) std::terminate();
            data.mCommitted = true;
        };
        if (mData->mDrops)
        {
            if (mData->mDrops->commit({this,
                [](void* context) noexcept {
                    return static_cast<PreparedOblivionPhysicalContact*>(context)->isValid();
                }, publish}).isEmpty()) return false;
        }
        else publish(this);
        if (mData->mContractedDisease)
            MWBase::Environment::get().getWindowManager()->messageBox(*mData->mContractedDisease);
        return true;
    }

    namespace
    {
        std::optional<float> contactEnchantmentChargeAfter(
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, const Ptr& owner, const Ptr& item)
        {
            std::optional<float> result;
            for (const auto& change : deltas.mEnchantmentChargeChanges)
                if (change.mOwner == owner && change.mItem == item)
                {
                    if (result) throw std::invalid_argument("duplicate dropped weapon charge request");
                    result = change.mCharge;
                }
            return result;
        }

        std::optional<float> disarmConditionAfterWear(
            const MWMechanics::OblivionPhysicalContactDeltas& deltas,
            const MWMechanics::OblivionPhysicalDisarm& disarm)
        {
            std::optional<float> result;
            for (const auto& change : deltas.mConditionChanges)
                if (change.mItem == disarm.mItem)
                {
                    if (change.mOwner != disarm.mOwner
                        || change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None)
                        throw std::invalid_argument("native disarm cannot duplicate equipment breakage");
                    result = change.mCondition;
                }
            return result;
        }
    }

    void World::Game::validateContactDisarms(const World& gameWorld, const MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        std::set<Ptr> owners;
        for (const auto& request : deltas.mDisarms)
        {
            if (request.mOwner.isEmpty() || request.mItem.isEmpty()
                || (request.mOwner != gameWorld.getPlayerConstPtr() && request.mOwner.getType() != ESM::REC_NPC_4
                    && request.mOwner.getType() != ESM::REC_CREA4)
                || request.mItem.getType() != ESM::REC_WEAP || !owners.insert(request.mOwner).second)
                throw std::invalid_argument("native disarm requires distinct native actor weapon owners");
            const auto id = OblivionProfileServices::nativeItemId(gameWorld.mStore, request.mItem.getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            const auto* weapon = form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (!weapon || (weapon->mFlags & ESM4::Rec_Persistent))
                throw std::invalid_argument("native disarm cannot drop an unresolved or quest weapon");
            (void)disarmConditionAfterWear(deltas, request);
        }
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact> World::Game::preparePhysicalContact(World& gameWorld,
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        return MWWorld::Game::preparePhysicalContactImpl(gameWorld, id, attacker, victim, deltas, blockHit, attackerRecoil, nullptr);
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact> World::Game::preparePhysicalContactImpl(World& gameWorld,
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil,
        PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis, bool preSpeechPhysicalHit)
    {
        MWWorld::Game::validateContactDisarms(gameWorld, deltas);
        auto contact = MWWorld::Game::preparePhysicalContactResources(gameWorld, id, attacker, victim, deltas,
            blockHit, attackerRecoil, previous, preSpeechParalysis, preSpeechPhysicalHit);
        if (!contact) return nullptr;
        // Defensive mastery can select a disarm while resources are prepared.
        // Its resolved request must reach the same drop factory as an explicit
        // Counter request before any contact or RNG state can publish.
        auto resolved = deltas;
        resolved.mDisarms = contact->mData->mResolvedDisarms;
        MWWorld::Game::validateContactDisarms(gameWorld, resolved);
        std::vector<EquippedWeaponDrop> drops;
        for (const auto& change : deltas.mConditionChanges)
            if (change.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Drop)
            {
                if (!gameWorld.mRendering || !gameWorld.mPhysics) return nullptr;
                auto* animation = dynamic_cast<MWRender::ESM4EquipmentAnimation*>(gameWorld.mRendering->getAnimation(change.mOwner));
                if (!animation) return nullptr;
                drops.push_back({change.mOwner, change.mItem, *animation, change.mCondition, false,
                    contactEnchantmentChargeAfter(deltas, change.mOwner, change.mItem)});
            }
        for (const auto& disarm : resolved.mDisarms)
        {
            if (!gameWorld.mRendering || !gameWorld.mPhysics) return nullptr;
            auto* animation = gameWorld.mRendering->getAnimation(disarm.mOwner);
            if (!animation) return nullptr;
            drops.push_back({disarm.mOwner, disarm.mItem, *animation, disarmConditionAfterWear(resolved, disarm), true,
                contactEnchantmentChargeAfter(resolved, disarm.mOwner, disarm.mItem)});
        }
        if (!drops.empty())
            contact->mData->mDrops = prepareEquippedWeaponDrops(gameWorld, gameWorld.mRendering->getObjects(), *gameWorld.mPhysics, drops);
        return contact;
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact> World::Game::preparePhysicalContactWithWeaponDrops(World& gameWorld,
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, MWRender::Objects& objects,
        MWPhysics::PhysicsSystem& physics, std::span<const EquippedWeaponDrop> drops)
    {
        MWWorld::Game::validateContactDisarms(gameWorld, deltas);
        auto contact = MWWorld::Game::preparePhysicalContactResources(gameWorld, id, attacker, victim, deltas);
        if (!contact) return nullptr;
        auto resolved = deltas;
        resolved.mDisarms = contact->mData->mResolvedDisarms;
        MWWorld::Game::validateContactDisarms(gameWorld, resolved);
        std::size_t expected = 0;
        for (const auto& change : deltas.mConditionChanges)
            if (change.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Drop)
            {
                ++expected;
                const auto count = std::count_if(drops.begin(), drops.end(), [&](const auto& drop) {
                    return drop.mActor == change.mOwner && drop.mItem == change.mItem
                        && drop.mConditionAfterWear == std::optional<float>(0.f) && !drop.mUseDefaultPlacement
                        && drop.mEnchantmentChargeAfter == contactEnchantmentChargeAfter(deltas, change.mOwner, change.mItem);
                });
                if (change.mCondition != 0 || change.mOwner.isEmpty() || change.mOwner == gameWorld.getPlayerPtr()
                    || (change.mOwner.getType() != ESM::REC_NPC_4 && change.mOwner.getType() != ESM::REC_CREA4) || count != 1)
                    throw std::invalid_argument("native contact drop requires one matching broken actor weapon");
            }
        for (const auto& disarm : resolved.mDisarms)
        {
            ++expected;
            const auto condition = disarmConditionAfterWear(resolved, disarm);
            if (std::count_if(drops.begin(), drops.end(), [&](const auto& drop) {
                    return drop.mActor == disarm.mOwner && drop.mItem == disarm.mItem
                        && drop.mConditionAfterWear == condition && drop.mUseDefaultPlacement
                        && drop.mEnchantmentChargeAfter == contactEnchantmentChargeAfter(resolved, disarm.mOwner, disarm.mItem);
                }) != 1)
                throw std::invalid_argument("native contact disarm requires one matching intact weapon drop");
        }
        if (expected == 0 || expected != drops.size())
            throw std::invalid_argument("native contact drop requests do not match contact dispositions");
        contact->mData->mDrops = prepareEquippedWeaponDrops(gameWorld, objects, physics, drops);
        return contact;
    }

    std::unique_ptr<World::Game::PreparedOblivionPhysicalContact> World::Game::preparePhysicalContactResources(World& gameWorld,
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil,
        PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis, bool preSpeechPhysicalHit)
    {
        if (!MWMechanics::combatService(gameWorld) || attacker.isEmpty())
            return nullptr;
        const bool player = attacker == gameWorld.getPlayerPtr();
        if (!player && attacker.getType() != ESM::REC_NPC_4 && attacker.getType() != ESM::REC_CREA4)
            return nullptr;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        if (!previous && !MWMechanics::combatService(gameWorld)->isActionPending(id, key))
            return nullptr;
        if (!victim.isEmpty() && victim != gameWorld.getPlayerPtr()
            && victim.getType() != ESM::REC_NPC_4 && victim.getType() != ESM::REC_CREA4)
            return nullptr;
        if (attackerRecoil && ((!blockHit && !previous)
            || (!player && attacker.getType() != ESM::REC_NPC_4 && attacker.getType() != ESM::REC_CREA4)))
            return nullptr;
        const bool essential = !victim.isEmpty() && victim.getClass().isEssential(victim);
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        if (blockHit && (victim.isEmpty() || (victim != gameWorld.getPlayerPtr()
                && victim.getType() != ESM::REC_NPC_4 && victim.getType() != ESM::REC_CREA4)))
            return nullptr;
        auto preparedDeltas = deltas;
        std::optional<std::string> contractedDisease;
        const auto* strike = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        if (!previous && victim == gameWorld.getPlayerPtr() && attacker.getType() == ESM::REC_CREA4
            && MWWorld::Game::hasBaseCombatPackage(gameWorld, key).value_or(false) && strike && strike->mStrike
            && strike->mStrike->mActionId == id && strike->mStrike->mWeaponBase.isNull())
        {
            const auto* carrier = MWMechanics::combatService(gameWorld)->findActorValues(key);
            if (carrier && carrier->mLeveledContactSpells && !carrier->mLeveledContactSpells->empty())
            {
                const auto sources = resolveOblivionCreatureContactSpellSources(gameWorld.mStore, carrier->mBase);
                if (!sources) return nullptr;
                for (const auto& selected : *carrier->mLeveledContactSpells)
                    if (std::none_of(sources->begin(), sources->end(), [&](const auto& source) {
                            return source.mList->containsSpell(selected);
                        }))
                        throw std::invalid_argument("native contact carrier lost its selected spell source");
                const auto& spell = carrier->mLeveledContactSpells->back();
                const std::array requested{spell};
                const auto disease = resolveOblivionPassiveAbilityInputs(gameWorld.mStore, requested).front();
                std::vector<const ESM4::GameSetting*> settings;
                std::set<ESM::FormId> seen;
                std::string message = "You have contracted %s.";
                for (const auto& setting : gameWorld.mStore.get<ESM4::GameSetting>())
                    if (seen.insert(setting.mId).second)
                    {
                        const auto* winning = gameWorld.mStore.get<ESM4::GameSetting>().search(setting.mId);
                        settings.push_back(winning);
                        if (Misc::StringUtils::ciEqual(winning->mEditorId, "sContractedDisease"))
                        {
                            const auto* text = std::get_if<std::string>(&winning->mData);
                            if (!text) throw std::invalid_argument("incorrect native disease notification setting type");
                            message = *text;
                        }
                    }
                const auto policy = ESM4::buildDiseaseTransferSettings(settings);
                // Draw placement is deliberately after prepared armor wear in
                // this fork. Native6171F0 runs before mitigation. Probability,
                // ownership and once-only RNG publication are preserved; an
                // identical original random sequence is not claimed.
                const auto state = preparedDeltas.mRandomTransition
                    ? preparedDeltas.mRandomTransition->mNextState : MWMechanics::combatService(gameWorld)->combatRandomState();
                const auto draw = ESM4::combatRandomDraw(state);
                const auto draws = preparedDeltas.mRandomTransition ? preparedDeltas.mRandomTransition->mDraws + 1 : 1;
                preparedDeltas.mRandomTransition = MWMechanics::OblivionCombatRandomTransition{
                    MWMechanics::combatService(gameWorld)->combatRandomState(), draw.mNextState, draws};
                const auto* receiving = MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1));
                if (!receiving || !receiving->mPassiveAbilities) return nullptr;
                if (ESM4::diseaseTransferSucceeds(
                        MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::ResistDisease),
                        policy.mBase, policy.mMultiplier, draw.mValue % ESM4::RandomDraw::PercentileCount)
                    && std::none_of(receiving->mPassiveAbilities->begin(), receiving->mPassiveAbilities->end(),
                        [&](const auto& owned) { return owned.mSpell == spell; }))
                {
                    if (!MWBase::Environment::get().getWindowManagerOrNull()) return nullptr;
                    preparedDeltas.mVictimDisease = std::make_shared<const ESM4::PassiveAbilityInput>(disease);
                    const auto* definition = gameWorld.mStore.search<ESM4::Spell>(spell);
                    contractedDisease = Misc::StringUtils::format(message, definition->mFullName);
                }
            }
        }
        const auto prepareHeldCancellation = [&](const Ptr& actor, const auto& request, auto& sources) {
            if (!request || (request->mKind != ESM4::MeleeReactionKind::Recoil
                    && request->mKind != ESM4::MeleeReactionKind::Stagger) || !sources.empty()) return true;
            const auto heldActor = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
            const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(heldActor);
            if (!state) return true;
            const auto hasResident = [](const auto& held) {
                return std::any_of(held.begin(), held.end(), [](const auto& entry) { return entry.resident(); });
            };
            if (!hasResident(state->mHeldBlocks)
                && (!state->mFirstPerson || !hasResident(state->mFirstPerson->mHeldBlocks))) return true;
            auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(actor));
            if (!animation) return false;
            const auto append = [&](MWRender::Animation& view, const auto& held, bool first) {
                for (const auto& entry : held)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = first;
                        sources.push_back(source);
                    }
            };
            try
            {
                append(*animation, state->mHeldBlocks, false);
                if (state->mFirstPerson && hasResident(state->mFirstPerson->mHeldBlocks))
                {
                    auto* peer = animation->getPlaybackPeer();
                    if (!peer) return false;
                    append(*peer, state->mFirstPerson->mHeldBlocks, true);
                }
                return true;
            }
            catch (const std::invalid_argument&) { return false; }
        };
        const auto prepareHeldEquipment = [&] {
            for (auto [owner, packet] : std::array<std::pair<Ptr,
                     std::optional<MWMechanics::OblivionHeldBlockEquipmentSources>*>, 2>{{
                     {attacker, &preparedDeltas.mAttackerHeldEquipment},
                     {victim, &preparedDeltas.mVictimHeldEquipment}}})
            {
                if (owner.isEmpty() || *packet) continue;
                const auto heldActor = owner == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                    : owner.getCellRef().getFormKey();
                const bool requested = std::any_of(preparedDeltas.mConditionChanges.begin(),
                    preparedDeltas.mConditionChanges.end(), [&](const auto& change) {
                        return change.mOwner == owner
                            && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None
                            && (change.mItem.getType() == ESM::REC_ARMO || owner == victim);
                    }) || std::any_of(preparedDeltas.mDisarms.begin(), preparedDeltas.mDisarms.end(),
                        [&](const auto& disarm) { return disarm.mOwner == owner; });
                if (!requested) continue;
                if (owner == gameWorld.getPlayerPtr() && gameWorld.getGodModeState()) continue;
                const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(heldActor);
                const auto resident = [](const auto& held) {
                    return std::any_of(held.begin(), held.end(), [](const auto& entry) { return entry.resident(); });
                };
                if (!state || (!resident(state->mHeldBlocks)
                        && (!state->mFirstPerson || !resident(state->mFirstPerson->mHeldBlocks)))) continue;
                if (MWMechanics::combatService(gameWorld)->getProcessAction(heldActor) != ESM4::ProcessAction::Block)
                    continue;
                auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(gameWorld).getAnimation(owner));
                if (!animation || !animation->getObjectRoot()) return false;
                MWMechanics::OblivionHeldBlockEquipmentSources prepared;
                prepared.mFirstPersonActive = owner == gameWorld.getPlayerPtr() && gameWorld.isFirstPerson();
                const auto append = [&](MWRender::Animation& view, const auto& held, bool first) {
                    for (const auto& entry : held)
                        if (entry.resident())
                        {
                            auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                            source.mFirstPerson = first;
                            prepared.mSequences.push_back(source);
                        }
                };
                try
                {
                    append(*animation, state->mHeldBlocks, false);
                    if (state->mFirstPerson && resident(state->mFirstPerson->mHeldBlocks))
                    {
                        auto* peer = animation->getPlaybackPeer();
                        if (!peer || !peer->getObjectRoot()) return false;
                        append(*peer, state->mFirstPerson->mHeldBlocks, true);
                    }
                }
                catch (const std::invalid_argument&) { return false; }
                *packet = std::move(prepared);
            }
            return true;
        };
        if (!prepareHeldCancellation(attacker, preparedDeltas.mAttackerReaction, preparedDeltas.mAttackerHeldSources)
            || (!victim.isEmpty() && !prepareHeldCancellation(victim,
                preparedDeltas.mVictimReaction, preparedDeltas.mVictimHeldSources))) return nullptr;
        if (!prepareHeldEquipment()) return nullptr;
        const auto prepare = [&] {
            const auto base = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
            if (preSpeechPhysicalHit)
            {
                if (!previous || !preparedDeltas.mVictimPhysicalHit)
                    throw std::logic_error("pre-speech physical hit requires its committed Backward prefix");
                const auto& hit = *preparedDeltas.mVictimPhysicalHit;
                return previous->mData->mContact->preparePreSpeechPhysicalHit(hit.mSourcePosition,
                    hit.mForce, hit.mStartedHour, gameWorld.mPlayer.get(), base, gameWorld.getGodModeState());
            }
            if (preSpeechParalysis)
            {
                if (!previous || !preparedDeltas.mVictimDefaultParalysisPower)
                    throw std::logic_error("pre-speech paralysis requires its committed forward-power prefix");
                return previous->mData->mContact->preparePreSpeechParalysis(
                    *preparedDeltas.mVictimDefaultParalysisPower, gameWorld.mPlayer.get(), base, gameWorld.getGodModeState());
            }
            return previous ? previous->mData->mContact->prepareContinuation(preparedDeltas, gameWorld.mPlayer.get(), base,
                                  gameWorld.getGodModeState())
                            : MWMechanics::combatService(gameWorld)->preparePhysicalContact(id, attacker, victim, preparedDeltas, gameWorld.mPlayer.get(),
                                  essential, recovery, base, gameWorld.getGodModeState());
        };
        auto contact = prepare();
        if (!contact) return nullptr;
        bool sidePowerQuery = false, sidePowerDisarmed = false;
        const auto* melee = MWMechanics::combatService(gameWorld)->findMeleeState(key);
        if (!previous && contact->victimRemainsAlive() && preparedDeltas.mOrdinaryHitArguments
            && melee && melee->mStrike && melee->mStrike->mActionId == id
            && (melee->mStrike->mKind == ESM4::MeleeStrikeKind::LeftPower
                || melee->mStrike->mKind == ESM4::MeleeStrikeKind::RightPower))
        {
            sidePowerQuery = true;
            // Stage disarm in the damage transaction, before speech callbacks.
            // Its draw follows wear, rather than requiring native RNG parity
            // with the later general-hit knockdown/speech selection.
            const auto selected = MWMechanics::prepareOblivionSidePowerConsequences(
                gameWorld, attacker, victim, melee->mStrike->mKind, preparedDeltas);
            if (!selected) return nullptr;
            sidePowerDisarmed = *selected;
            if (sidePowerDisarmed && !preparedDeltas.mDeferSidePowerStagger
                && !MWWorld::Game::prepareStaggerReaction(gameWorld, id, victim, preparedDeltas)) return nullptr;
        }
        const bool defensiveQuery = blockHit && !deltas.mVictimCounterRequested && contact->victimRemainsAlive();
        bool counterSelected = deltas.mVictimCounterRequested;
        if (defensiveQuery)
        {
            const auto outcome = MWMechanics::prepareOblivionDefensiveBlockConsequences(
                gameWorld, attacker, victim, preparedDeltas, previous != nullptr);
            if (!outcome) return nullptr;
            counterSelected = outcome->mCounterSelected;
        }
        const bool stagger = preparedDeltas.mVictimReaction
            && preparedDeltas.mVictimReaction->mKind == ESM4::MeleeReactionKind::Stagger;
        const bool suppressBlockHit = (previous && previous->mData->mSuppressBlockHit)
            || std::any_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                return change.mOwner == victim && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None;
            });
        if (blockHit && !counterSelected && !stagger && contact->victimRemainsAlive() && !suppressBlockHit)
        {
            if (!MWWorld::Game::prepareBlockHitReaction(gameWorld, id, victim, preparedDeltas)) return nullptr;
        }
        if (attackerRecoil && !counterSelected && (contact->victimRemainsAlive() || (previous && !blockHit))
            && !MWWorld::Game::prepareContactReaction(gameWorld, id, attacker, ESM4::MeleeReactionKind::Recoil, true, preparedDeltas))
            return nullptr;
        if (preparedDeltas.mVictimCounterRequested && !preparedDeltas.mVictimCounter && contact->victimRemainsAlive()
            && !MWWorld::Game::prepareCounterStrike(gameWorld, victim, preparedDeltas)) return nullptr;
        if (!prepareHeldCancellation(attacker, preparedDeltas.mAttackerReaction, preparedDeltas.mAttackerHeldSources)
            || (!victim.isEmpty() && !prepareHeldCancellation(victim,
                preparedDeltas.mVictimReaction, preparedDeltas.mVictimHeldSources))) return nullptr;
        if (!prepareHeldEquipment()) return nullptr;
        if (sidePowerQuery || defensiveQuery || preparedDeltas.mVictimReaction || preparedDeltas.mAttackerReaction || preparedDeltas.mVictimCounter)
        {
            contact = prepare();
            if (!contact) return nullptr;
        }
        auto data = std::make_unique<PreparedOblivionPhysicalContact::Data>();
        data->mWorld = &gameWorld;
        data->mId = id;
        data->mAttacker = attacker;
        data->mVictim = victim;
        data->mCanContinue = !previous && !blockHit && !attackerRecoil;
        data->mSuppressBlockHit = suppressBlockHit;
        data->mIdentity = gameWorld.mWorldLifetime;
        data->mGeneration = gameWorld.mClearGeneration;
        data->mCombat = MWMechanics::combatService(gameWorld);
        data->mPlayer = gameWorld.mPlayer.get();
        data->mPhysics = gameWorld.mPhysics.get();
        data->mScene = gameWorld.mWorldScene.get();
        data->mGodMode = gameWorld.getGodModeState();
        data->mRandomDraws = preparedDeltas.mRandomTransition ? preparedDeltas.mRandomTransition->mDraws : 0;
        data->mSidePowerDisarmed = sidePowerDisarmed;
        data->mCounterSelected = counterSelected;
        data->mCounterPrepared = preparedDeltas.mVictimCounter.has_value();
        data->mContact = std::move(contact);
        data->mResolvedDisarms = preparedDeltas.mDisarms;
        for (const auto& [owner, requested] : std::array<std::pair<Ptr, bool>, 2>{{
                 {attacker, preparedDeltas.mAttackerReaction.has_value()},
                 {victim, preparedDeltas.mVictimReaction.has_value() || preparedDeltas.mVictimCounter.has_value()}}})
            if (requested)
                if (const auto* animation = static_cast<const World&>(gameWorld).getAnimation(owner))
                {
                    data->mReactionBindings.push_back({owner, animation, animation->getObjectRoot()});
                    const bool firstRequested = owner == attacker ? preparedDeltas.mAttackerFirstPerson.has_value()
                        : preparedDeltas.mVictimFirstPerson.has_value()
                            || (preparedDeltas.mVictimCounter && preparedDeltas.mVictimCounter->mFirstPerson);
                    if (firstRequested)
                    {
                        const auto* first = animation->getPlaybackPeer();
                        if (!first) return nullptr;
                        data->mReactionBindings.push_back({owner, first, first->getObjectRoot(), true});
                    }
                }
        for (const auto& [owner, packet] : std::array<std::pair<Ptr,
                 const std::optional<MWMechanics::OblivionHeldBlockEquipmentSources>*>, 2>{{
                 {attacker, &preparedDeltas.mAttackerHeldEquipment},
                 {victim, &preparedDeltas.mVictimHeldEquipment}}})
            if (*packet)
                if (const auto* animation = static_cast<const World&>(gameWorld).getAnimation(owner))
                {
                    if (!animation->getObjectRoot()) return nullptr;
                    data->mReactionBindings.push_back({owner, animation, animation->getObjectRoot()});
                    if (owner == gameWorld.getPlayerPtr())
                    {
                        const bool first = gameWorld.isFirstPerson();
                        if (first != (*packet)->mFirstPersonActive) return nullptr;
                        data->mEquipmentFirstPerson = first;
                    }
                    if (std::any_of((*packet)->mSequences.begin(), (*packet)->mSequences.end(),
                            [](const auto& source) { return source.mFirstPerson; }))
                    {
                        const auto* peer = animation->getPlaybackPeer();
                        if (!peer || !peer->getObjectRoot()) return nullptr;
                        data->mReactionBindings.push_back({owner, peer, peer->getObjectRoot(), true});
                    }
                }
        for (const auto& condition : deltas.mConditionChanges)
            if (condition.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Unequip)
                data->mNotifications.push_back(MWWorld::Game::prepareEquipmentNotification(gameWorld,
                    [contact = data->mContact, item = condition.mItem] { contact->notifyEquipmentChange(item); }));
        if (!previous && !victim.isEmpty() && deltas.mOrdinaryHitArguments
            && deltas.mOrdinaryHitArguments->mDamagePath)
        {
            const auto& hit = *deltas.mOrdinaryHitArguments;
            constexpr unsigned unusedSkill = 255;
            const unsigned skill = player ? hit.mUsedSkill : victim == gameWorld.getPlayerPtr() && hit.mActiveBlock
                ? static_cast<unsigned>(ESM4::AV::Block) : unusedSkill;
            if (skill != unusedSkill)
                if (auto next = prepareOblivionCharacterGenerationSkillUse(gameWorld, skill, 0, 1.f))
                {
                    data->mHasCharacterGenerationChange = true;
                    data->mCharacterGenerationBefore = Oblivion::playerState(*gameWorld.mPlayer).getCharacterGenerationState();
                    data->mCharacterGenerationAfter = std::move(next);
                }
        }
        data->mRegistry.emplace(gameWorld.mWorldModel.prepareRegistryGuard());
        data->mContractedDisease = std::move(contractedDisease);
        return std::unique_ptr<PreparedOblivionPhysicalContact>(new PreparedOblivionPhysicalContact(std::move(data)));
    }

    bool World::Game::supportsEnemyHitNotification(const World& gameWorld, const Ptr& attacker, const Ptr& victim)
    {
        if (!MWMechanics::combatService(gameWorld) || !activeSnapshot(gameWorld) || !gameWorld.mPlayer || attacker.isEmpty() || victim.isEmpty()
            || attacker != gameWorld.getPlayerConstPtr() || victim.getType() != ESM::REC_NPC_4) return false;
        const auto owner = victim.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(owner);
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(owner);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || !MWWorld::Game::getIgnoreFriendlyHits(gameWorld, owner).has_value()) return false;
        const auto controller = activeSnapshot(gameWorld)->mCombatControllers.find(owner);
        if (controller == activeSnapshot(gameWorld)->mCombatControllers.end()
            || controller->second.size() != 1) return false;
        const auto& target = controller->second.front();
        if (target.mTarget != ESM::FormKey::dynamic("player", 1) || target.mMarker != 1) return false;
        const auto policy = MWMechanics::combatService(gameWorld)->resolveCombatPolicy(gameWorld.mStore, values->mBase, owner);
        return !policy.mStyle.isNull() && MWMechanics::isOblivionStationaryMeleeStyle(policy.mStandard);
    }

    std::optional<unsigned> World::Game::commitPlayerNpcHit(World& gameWorld, std::uint64_t id,
        const Ptr& attacker, const Ptr& victim, const MWMechanics::OblivionPhysicalContactDeltas& deltas, const std::function<void()>& beforeDamage)
    {
        auto* combat = MWMechanics::combatService(gameWorld);
        const auto player = gameWorld.getPlayerPtr();
        if (!combat || attacker.isEmpty() || victim.isEmpty() || !deltas.mOrdinaryHitArguments
            || (attacker != player && victim != player)
            || (attacker != player && attacker.getType() != ESM::REC_NPC_4)
            || (victim != player && victim.getType() != ESM::REC_NPC_4)) return std::nullopt;
        const auto attackerKey = attacker == player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        if (!combat->isActionPending(id, attackerKey)) return std::nullopt;
        const auto* melee = combat->findMeleeState(attackerKey);
        const bool backwardPower = melee && melee->mStrike && melee->mStrike->mActionId == id
            && melee->mStrike->mKind == ESM4::MeleeStrikeKind::BackwardPower;
        const bool forwardPower = melee && melee->mStrike && melee->mStrike->mActionId == id
            && melee->mStrike->mKind == ESM4::MeleeStrikeKind::ForwardPower;
        if (forwardPower && !supportsOblivionDefaultCombatParalysis(gameWorld.mStore)) return std::nullopt;
        const bool enemyNotification = MWWorld::Game::supportsEnemyHitNotification(gameWorld, attacker, victim);
        const auto raw = *deltas.mOrdinaryHitArguments;
        if (!ESM4::AV::isSkill(raw.mUsedSkill) || deltas.mKnockback
            || deltas.mAttackerReaction || deltas.mVictimReaction || deltas.mVictimCounterRequested
            || deltas.mVictimCounter || !deltas.mDisarms.empty())
            throw std::invalid_argument("ordinary hit requires an unfinished resource prefix");
        if (!std::isfinite(raw.mHealth) || raw.mHealth < 0
            || !std::isfinite(raw.mFatigue) || raw.mFatigue < 0
            || !std::isfinite(raw.mPreArmorDamage) || raw.mPreArmorDamage < 0
            || !std::isfinite(raw.mBlockAbsorbedFraction)
            || raw.mBlockAbsorbedFraction < 0 || raw.mBlockAbsorbedFraction > 1)
            throw std::invalid_argument("ordinary hit arguments outside the native supported domain");
        const auto preArmorDamage = ESM4::convertActorBaseFloat(
            raw.mPreArmorDamage, ESM4::ActorValueConversionMode::Sse);
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : gameWorld.mStore.get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second) settings.push_back(gameWorld.mStore.get<ESM4::GameSetting>().search(record.mId));
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto knockdown = ESM4::buildKnockdownSettings(settings);
        const auto speech = ESM4::buildOrdinaryHitSpeechSettings(settings);
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const auto procs = ESM4::buildMasteryProcSettings(settings);
        const auto cone = ESM4::buildCombatHitConeAngle(settings);
        const auto physicalHitForce = backwardPower
            ? ESM4::masteryPhysicalKnockdownForce(ESM4::buildMasteryKnockdownForceSettings(settings)) : 0.f;
        const auto startRandom = combat->combatRandomState();
        auto prefixDeltas = deltas;
        prefixDeltas.mDeferSidePowerStagger = true;
        auto prefixContact = MWWorld::Game::preparePhysicalContact(gameWorld, id, attacker, victim, prefixDeltas);
        if (!prefixContact) return std::nullopt;
        const auto attackerLease = attacker.getRefData().prepareRuntimeIdentity();
        const auto victimLease = victim.getRefData().prepareRuntimeIdentity();
        const auto worldLease = std::weak_ptr<const char>(gameWorld.mWorldLifetime);
        const auto generation = gameWorld.mClearGeneration;
        if (!prefixContact->isValid()) return std::nullopt;
        if (beforeDamage) beforeDamage();
        if (!prefixContact->commit()) return std::nullopt;
        const auto contextExists = [&] {
            return !worldLease.expired() && !attackerLease.expired() && !victimLease.expired()
                && gameWorld.mClearGeneration == generation && MWMechanics::combatService(gameWorld) == combat;
        };
        if (!contextExists()) return std::nullopt;
        const auto key = [&](const Ptr& actor) {
            return actor == player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        };
        const auto integer = [&](const Ptr& actor, std::uint8_t av) {
            return actor == player ? combat->getPlayerIntegerValue(av) : combat->getNonPlayerIntegerValue(actor, av);
        };
        const auto base = [&](const Ptr& actor, std::uint8_t av) {
            return actor == player ? combat->getPlayerBaseValue(av) : combat->getNonPlayerBaseValue(key(actor), av, gameWorld.mStore);
        };
        const auto* receiving = combat->findActorValues(key(victim));
        const auto* life = combat->findActorLife(key(victim));
        if (!receiving || !life) return std::nullopt;
        const float fatigue = victim == player ? combat->getPlayerValue(ESM4::AV::Fatigue)
                                               : combat->getNonPlayerValue(victim, ESM4::AV::Fatigue);
        ESM4::OrdinaryHitReactionInput input{ raw.mHealth, raw.mFatigue, preArmorDamage,
            integer(victim, ESM4::AV::Fatigue), integer(victim, ESM4::AV::Agility), integer(victim, ESM4::AV::Luck),
            integer(victim, ESM4::AV::Health),
            ESM4::combatFatigueRatio(fatigue, ESM4::combatBaseValue(receiving->mValues[ESM4::AV::Fatigue].mBase)),
            base(attacker, raw.mUsedSkill), base(victim, ESM4::AV::Speed), 0,
            life->mPhase == ESM4::ActorLifePhase::Alive, false,
            { 0, 0, raw.mBlockAbsorbedFraction, raw.mBareHandBlock, raw.mActiveBlock, false, raw.mAttackerHasWeapon },
            raw.mDamagePath };
        std::array<std::uint16_t, 3> draws;
        auto cursor = combat->combatRandomState();
        for (auto& value : draws) { const auto draw = ESM4::combatRandomDraw(cursor); value = draw.mValue; cursor = draw.mNextState; }
        const auto masteryPrefix = ESM4::hitMasteryPrefix(input,
            forwardPower ? ESM4::MasteryAttack::Forward
                : backwardPower ? ESM4::MasteryAttack::Backward : ESM4::MasteryAttack::Normal,
            draws, knockdown, physical, procs, mastery);
        for (unsigned i = 0; i < masteryPrefix.mDraws; ++i) combat->drawNativeRandom();
        if (masteryPrefix.mParalysis)
        {
            auto effect = prefixContact->prepareDefaultParalysisBeforeSpeech();
            if (!effect || !effect->commit())
                throw std::runtime_error("forward-power paralysis rejected after accepted damage");
            Log(Debug::Verbose) << "M15 forward-power paralysis published: actor=" << key(victim).serialize()
                                << " cause=" << id;
        }
        if (masteryPrefix.mPhysicalKnockdown)
        {
            auto effect = prefixContact->preparePhysicalKnockdownBeforeSpeech(physicalHitForce);
            if (!effect || !effect->commit())
                throw std::runtime_error("Backward-power knockdown rejected after accepted damage");
            Log(Debug::Verbose) << "M15 Backward-power physical hit published: actor=" << key(victim).serialize()
                                << " cause=" << id;
        }
        const auto speechDraw = ESM4::combatRandomDraw(combat->combatRandomState());
        const std::array<std::uint16_t, 1> speechDraws{speechDraw.mValue};
        const auto prefix = ESM4::hitSpeechDecision(input, masteryPrefix.mDamageFlag, speechDraws, speech);
        for (unsigned i = 0; i < prefix.mDraws; ++i) combat->drawNativeRandom();
        const auto dispatchHitSpeech = [&] {
            const auto* current = combat->findActorValues(key(victim));
            if (!current) return;
            // Existing typed constructors expose Low/Active processes; the
            // independent SetUnconscious actor-state producer remains separate.
            const bool sneaking = current->mProcess == ESM4::ActorValueProcess::Active
                && victim.getClass().getCreatureStats(victim).getStance(MWMechanics::CreatureStats::Stance_Sneak)
                && !gameWorld.isSwimming(victim);
            if (!sneaking && (victim == player || !combat->sceneIsComplex() || combat->drawNativeRandom() % 8 == 0))
            {
                // These pairs need no approximation of the native performance
                // counter: a Player listener bypasses distance, and a Player
                // speaker is at distance0 from that same Player.
                if (auto* scripts = scriptHost(gameWorld))
                    scripts->dispatchAutomaticDialogueResponse(gameWorld.mStore.findEsm4FormKey("Hit").value_or(ESM::FormKey{}), victim, attacker);
            }
        };
        if (prefix.mHitSpeech) dispatchHitSpeech();
        if (!contextExists()) return std::nullopt;
        MWMechanics::OblivionPhysicalContactDeltas tail;
        bool staggerSelected = false;
        const bool sidePowerDisarmed = prefixContact->mData->mSidePowerDisarmed;
        if ((sidePowerDisarmed || prefix.mDamageFlag) && combat->getProcessKnockedState(key(victim)) == 0)
        {
            const auto& from = attacker.getRefData().getPosition();
            const auto& to = victim.getRefData().getPosition();
            const float dx = static_cast<float>(double(from.pos[0]) - to.pos[0]);
            const float dy = static_cast<float>(double(from.pos[1]) - to.pos[1]);
            staggerSelected = sidePowerDisarmed || ESM4::combatHitCone(to.rot[2], std::atan2(dx, dy), cone).mInside;
            if (staggerSelected && !MWWorld::Game::prepareStaggerReaction(gameWorld, id, victim, tail))
                throw std::runtime_error("ordinary hit Stagger cannot bind its current native resources");
        }
        // Query after speech/result callbacks and Stagger resource selection.
        input.mBlock.mBaseBlock = base(victim, ESM4::AV::Block);
        input.mBlock.mBaseHandToHand = base(victim, ESM4::AV::HandToHand);
        const auto lowerDraw = ESM4::combatRandomDraw(tail.mRandomTransition
            ? tail.mRandomTransition->mNextState : combat->combatRandomState());
        const std::array<std::uint16_t, 1> lowerDraws{lowerDraw.mValue};
        const auto block = ESM4::ordinaryHitBlockTail(input.mBlock, lowerDraws, procs, mastery);
        if (block.mDraws)
            tail.mRandomTransition = combat->prepareCombatRandom(
                (tail.mRandomTransition ? tail.mRandomTransition->mDraws : 0) + block.mDraws);
        // The caller's local4F suppresses general force even if Stagger had no
        // asset. Counter/BlockHit suppression instead uses actual action8.
        if (!block.mBlockedDispatch && !staggerSelected && victim != player
            && combat->getProcessKnockedState(key(victim)) == 0 && integer(victim, ESM4::AV::Speed) > 0)
        {
            const auto* actorPhysics = gameWorld.mPhysics ? gameWorld.mPhysics->getActor(victim) : nullptr;
            if (actorPhysics && actorPhysics->getCollisionMode())
            {
                const auto& from = attacker.getRefData().getPosition();
                const auto& to = victim.getRefData().getPosition();
                std::array<float, 3> delta;
                for (std::size_t i = 0; i < delta.size(); ++i) delta[i] = static_cast<float>(double(to.pos[i]) - from.pos[i]);
                tail.mKnockback = MWMechanics::OblivionKnockbackContact{delta, input.mPreArmorDamage,
                    base(victim, ESM4::AV::Fatigue), ESM4::buildKnockbackSettings(settings), physical};
            }
        }
        auto continuation = prefixContact->prepareContinuation(tail, block.mBlockedDispatch,
            block.mBlockedDispatch || block.mAttackerRecoil);
        if (!continuation || !continuation->commit())
            throw std::runtime_error("ordinary hit continuation rejected after accepted damage");
        if (!contextExists()) return std::nullopt;
        if (enemyNotification)
        {
            // Original virtual3A8 runs after resource, speech and reaction
            // consequences. Dead receivers return before counter mutation.
            const auto* currentLife = combat->findActorLife(key(victim));
            if (currentLife && currentLife->mPhase == ESM4::ActorLifePhase::Alive)
            {
                if (!MWWorld::Game::supportsEnemyHitNotification(gameWorld, attacker, victim))
                    throw std::runtime_error("NPC hit notification left the stationary enemy domain after callbacks");
                const auto owner = key(victim);
                const bool ignored = *MWWorld::Game::getIgnoreFriendlyHits(gameWorld, owner);
                const auto before = MWWorld::Game::getFriendHit(gameWorld, owner, key(attacker)).value();
                if (ignored)
                {
                    // 5FE6F7 skips increment for IgnoreFriendlyHits with a
                    // current C, then5FE76F requests a second Hit response.
                    dispatchHitSpeech();
                    if (!contextExists()) return std::nullopt;
                }
                else if (const auto found = activeSnapshot(gameWorld)->mFriendHitCounters.find(owner);
                    found != activeSnapshot(gameWorld)->mFriendHitCounters.end())
                {
                    ESM4::FriendHitCounters counters(true, found->second);
                    counters.remove(key(attacker)); // Only the first match; keep the allocated owner.
                    std::vector<ESM4::FriendHitEntry> entries(counters.entries().begin(), counters.entries().end());
                    found->second.swap(entries);
                }
                // The S4 stationary policy re-evaluates its single live enemy
                // and reaction state each actor frame. Full624C90 replanning,
                // multi-target scoring and aggression remain S7 policy work.
                if (gameWorld.eventRecorder())
                    gameWorld.eventRecorder()->record("enemy-hit-notification", {{"actor", owner.serialize()},
                        {"attacker", key(attacker).serialize()}, {"action", id}, {"ignored", ignored},
                        {"counter_before", before}, {"counter_after", MWWorld::Game::getFriendHit(gameWorld, owner, key(attacker)).value()},
                        {"secondary_speech_requested", ignored}});
            }
        }
        const unsigned consumed = ESM4::combatRandomDistance(startRandom, combat->combatRandomState());
        if (gameWorld.eventRecorder())
            gameWorld.eventRecorder()->record("ordinary-hit-phases", {{"actor", key(attacker).serialize()},
                {"victim", key(victim).serialize()}, {"action", id}, {"prefix_draws", masteryPrefix.mDraws + prefix.mDraws},
                {"damage_flag", prefix.mDamageFlag}, {"side_power_disarmed", sidePowerDisarmed}, {"speech_requested", prefix.mHitSpeech},
                {"stagger_selected", staggerSelected}, {"stagger_prepared", tail.mVictimReaction.has_value()},
                {"blocked_dispatch", block.mBlockedDispatch}, {"lower_recoil_draws", block.mDraws},
                {"lower_recoil_selected", block.mAttackerRecoil},
                {"counter_selected", continuation->mData->mCounterSelected},
                {"counter_prepared", continuation->mData->mCounterPrepared},
                {"rng_before", startRandom}, {"rng_after", combat->combatRandomState()}, {"draws", consumed}});
        return consumed;
    }

    bool World::Game::commitPhysicalContact(World& gameWorld, std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        auto prepared = MWWorld::Game::preparePhysicalContact(gameWorld, id, attacker, victim, deltas);
        return prepared && prepared->commit();
    }
}
