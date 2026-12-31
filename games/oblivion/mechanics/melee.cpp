#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/input/gamepad.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/enchanting.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <games/oblivion/rules/actiontiming.hpp>
#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/armorslots.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/randomdraw.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include "oblivionai.hpp"
#include <games/oblivion/world/oblivionroles.hpp>
#include "oblivionmelee.hpp"

#include <games/oblivion/ui/windows.hpp>
#include "spellrules.hpp"

#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwmechanics/steering.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionactorupdatesettings.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwsound/nativeaudioutils.hpp>
#include <components/debug/debuglog.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <components/esm3/loadarmo.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/stealthrules.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/strikeeffects.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <set>
#include <stdexcept>
#include <variant>
#include <vector>

namespace MWMechanics
{
    bool isOblivionStationaryMeleeStyle(const ESM4::CombatStyleStandard& style)
    {
        constexpr auto stationaryFlags = static_cast<std::uint8_t>(ESM4::CombatStyleFlag::ChooseAttackChance)
            | static_cast<std::uint8_t>(ESM4::CombatStyleFlag::DisableFleeing);
        return style.mFlags == stationaryFlags && style.mAttackChance == ESM4::FullPercent
            && style.mBlockChance == 0 && style.mDodgeChance == 0 && style.mAcrobaticDodgeChance == 0
            && (style.mPowerAttackChance == 0 || style.mPowerAttackChance == ESM4::FullPercent)
            && style.mIdle.mMinimum == 0 && style.mIdle.mMaximum == 0
            && style.mHold.mMinimum == 0 && style.mHold.mMaximum == 0
            && style.mAttackRecoilBonus == 0 && style.mAttackUnconsciousBonus == 0 && style.mAttackUnarmedBonus == 0
            && style.mPowerAttackRecoilBonus == 0 && style.mPowerAttackUnconsciousBonus == 0
            && style.mDoNotAcquire;
    }

    ESM4::MeleeStrikeKind selectOblivionStationaryMeleeStrike(
        const ESM4::CombatStyleStandard& style, bool preferLeft)
    {
        if (!isOblivionStationaryMeleeStyle(style))
            throw std::invalid_argument("unsupported stationary melee selection style");
        // The S4 policy admits deterministic endpoints only. A power intent
        // starts its actual power sequence, without a preliminary ordinary hit
        // or a fabricated held-input delay.
        return style.mPowerAttackChance == ESM4::FullPercent ? ESM4::MeleeStrikeKind::StandingPower
            : preferLeft ? ESM4::MeleeStrikeKind::Left : ESM4::MeleeStrikeKind::Right;
    }

    OblivionMeleeSequenceMetadata captureOblivionMeleeSequenceMetadata(
        MWRender::Animation& animation, std::string_view group, bool reaction)
    {
        const auto* source = animation.getControllerSequenceMetadata(group);
        if (!source || (source->mCycleType != 2 && (reaction || source->mCycleType != 0)))
            throw std::invalid_argument("native reaction requires clamp; outgoing sequence requires loop or clamp");
        std::vector<ESM4::MeleeTextKey> raw;
        raw.reserve(source->mTextKeys.size());
        for (const auto& [time, text] : source->mTextKeys) raw.push_back({time, text});
        const auto frames = ESM4::meleeBlendFrames(raw);
        const auto blend = std::bit_cast<std::int8_t>(frames);
        // Reviewed original General INI defaults. Custom original INI import
        // is separate: fAnimationDefaultBlend=.1 and fAnimationMult=1.
        const float retirement = ESM4::meleeBlendSeconds(blend);
        OblivionMeleeSequenceMetadata result{group, source->mFrequency,
            source->mStartTime, source->mStopTime, source->mTimelineStart, source->mTimelineStop, {}, retirement};
        result.mBlendFrames = frames;
        result.mCycle = source->mCycleType == 0 ? ESM4::MeleeSequenceCycle::Loop : ESM4::MeleeSequenceCycle::Clamp;
        if (reaction)
        {
            const auto keys = ESM4::reactionKeyTimes(raw);
            if (keys.mMatchedCount != 2)
                throw std::invalid_argument("native reaction requires Start/End keys");
            result.mReactionKeys = keys.mTimes;
        }
        result.validate();
        return result;
    }

    OblivionMeleeAcquisitionSettings resolveOblivionMeleeAcquisitionSettings(
        std::span<const ESM4::GameSetting* const> settings)
    {
        const float cone = ESM4::buildCombatHitConeAngle(settings); // Validates the winning inventory.
        float slope = 48.f;
        for (const auto* setting : settings)
            if (Misc::StringUtils::ciEqual(setting->mEditorId, "fAICombatSlopeDifference"))
            {
                const auto* value = std::get_if<float>(&setting->mData);
                if (!value)
                    throw std::invalid_argument("incorrect native melee slope setting type");
                slope = *value;
            }
        if (!std::isfinite(slope) || slope < 0)
            throw std::invalid_argument("invalid native melee slope difference");
        return {cone, slope};
    }

    ESM4::MeleeDistanceActor oblivionMeleeBody(const MWPhysics::Actor& body,
        float combatScale, bool swimming)
    {
        const auto ptr = body.getPtr();
        const auto position = ptr.getRefData().getPosition().asVec3();
        const auto center = body.getCollisionObjectPosition();
        const auto extents = body.getHalfExtents();
        const auto originalCenter = body.getOriginalCollisionCenter();
        const auto originalExtents = body.getOriginalHalfExtents();
        return {{position.x(), position.y(), position.z()},
            static_cast<float>(double(center.z()) - extents.z() - position.z()),
            static_cast<float>(double(center.z()) + extents.z() - position.z()),
            static_cast<float>(double(originalCenter.y()) + originalExtents.y()),
            combatScale, true, swimming};
    }

    static std::optional<MWWorld::Ptr> queryOblivionMeleeContact(MWBase::World& world,
        std::optional<std::uint64_t> actionId, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& selectedTarget, float reach, bool requireFacing = true)
    {
        if (!std::isfinite(reach) || reach < 0)
            throw std::invalid_argument("invalid native melee acquisition reach");
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || attacker.isEmpty())
            return std::nullopt;
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(&world);
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service)
            return std::nullopt;
        const auto player = world.getPlayerPtr();
        const auto nativeActor = [&](const MWWorld::Ptr& ptr) {
            return !ptr.isEmpty() && (ptr == player || ptr.getType() == ESM::REC_NPC_4
                || ptr.getType() == ESM::REC_CREA4);
        };
        const auto actorKey = [&](const MWWorld::Ptr& ptr) {
            return ptr == player ? ESM::FormKey::dynamic("player", 1) : ptr.getCellRef().getFormKey();
        };
        if (!nativeActor(attacker))
            return std::nullopt;
        const auto source = actorKey(attacker);
        const char* traceActor = std::getenv("OPENMW_OBLIVION_MELEE_TRACE");
        const bool trace = traceActor && source.serialize() == traceActor;
        if (actionId && !service->isActionPending(*actionId, source))
            return std::nullopt;
        const auto* life = service->findActorLife(source);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return std::nullopt;
        if (attacker != player)
            (void)service->getNonPlayerValue(attacker, ESM4::AV::Health); // Validate actual base/Ptr binding.
        const auto* physics = dynamic_cast<const MWPhysics::PhysicsSystem*>(world.getRayCasting());
        const auto* sourceBody = physics ? physics->getActor(attacker) : nullptr;
        if (!sourceBody || !attacker.isInCell() || !attacker.getRefData().isEnabled())
            return std::nullopt;
        const auto scale = [](const MWWorld::Ptr& ptr) {
            const float placed = ptr.getCellRef().getScale();
            osg::Vec3f value(placed, placed, placed);
            ptr.getClass().adjustScale(ptr, value, true);
            return value.z(); // Native NPC reach uses race height, not race weight.
        };
        const auto swimming = [&](const MWWorld::Ptr& ptr) {
            const auto* values = service->findActorValues(actorKey(ptr));
            // Only active actors expose swimming state.
            return values && values->mProcess == ESM4::ActorValueProcess::Active && world.isSwimming(ptr);
        };
        const auto sourceGeometry = oblivionMeleeBody(*sourceBody, scale(attacker), swimming(attacker));
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const auto acquisition = resolveOblivionMeleeAcquisitionSettings(settings);
        std::vector<MWWorld::Ptr> actors;
        if (!selectedTarget.isEmpty())
            actors.push_back(selectedTarget);
        else
            MWBase::Environment::get().getMechanicsManager()->getActorsInRange(
                attacker.getRefData().getPosition().asVec3(), std::numeric_limits<float>::max(), actors);
        std::vector<ESM4::MeleeContactCandidate> candidates;
        candidates.reserve(actors.size());
        const auto* scripts = actionId ? MWWorld::scriptHost(*nativeWorld) : nullptr;
        for (const auto& target : actors)
        {
            ESM4::MeleeContactCandidate candidate{std::numeric_limits<float>::max(), 0, false, false};
            // A forced combat target can be a ghost. Keep the target for AI reach
            // queries, but exclude its collision body when the strike lands.
            const auto* body = nativeActor(target) && target != attacker && target.isInCell()
                && target.getRefData().isEnabled() && !(scripts && scripts->isGhost(actorKey(target)))
                ? physics->getActor(target) : nullptr;
            if (body && target.getCell()->getCell()->getWorldSpace()
                == attacker.getCell()->getCell()->getWorldSpace())
            {
                const auto* targetLife = service->findActorLife(actorKey(target));
                candidate.mEligible = targetLife && (actionId ? targetLife->mPhase != ESM4::ActorLifePhase::Dead
                    : targetLife->mPhase == ESM4::ActorLifePhase::Alive);
                const auto geometry = oblivionMeleeBody(*body, scale(target), swimming(target));
                const auto& a = sourceGeometry.mPosition;
                const auto& b = geometry.mPosition;
                const float dx = b[0] - a[0];
                const float dy = b[1] - a[1];
                const float dz = b[2] - a[2];
                const float squared = static_cast<float>(double(dx) * dx + double(dy) * dy + double(dz) * dz);
                const float rawDistance = static_cast<float>(std::sqrt(double(squared)));
                candidate.mDistance = ESM4::meleeContactDistance(rawDistance, sourceGeometry,
                    geometry, !selectedTarget.isEmpty(), acquisition.mSlopeDifference);
                const auto facing = ESM4::combatHitCone(attacker.getRefData().getPosition().rot[2],
                    std::atan2(dx, dy), acquisition.mConeDegrees);
                candidate.mFacingDegrees = facing.mDegrees;
                candidate.mInsideCone = !requireFacing || facing.mInside;
                if (trace)
                    Log(Debug::Verbose) << "M15 melee geometry: actor=" << source.serialize()
                        << " target=" << actorKey(target).serialize() << " reach=" << reach
                        << " raw_distance=" << rawDistance << " distance=" << candidate.mDistance
                        << " eligible=" << candidate.mEligible << " inside_cone=" << candidate.mInsideCone
                        << " source_scale=" << sourceGeometry.mScale << " target_scale=" << geometry.mScale
                        << " source_max_y=" << sourceGeometry.mMaximumY << " target_max_y=" << geometry.mMaximumY
                        << " source_z=" << a[2] << " target_z=" << b[2];
            }
            candidates.push_back(candidate);
        }
        const auto selected = ESM4::selectMeleeContact(candidates, reach,
            selectedTarget.isEmpty() ? std::nullopt : std::optional<std::size_t>{0});
        const bool visible = selected && world.getLOS(attacker, actors[*selected]);
        if (trace)
            Log(Debug::Verbose) << "M15 melee acquisition: actor=" << source.serialize()
                << " selected=" << (selected ? actorKey(actors[*selected]).serialize() : "none")
                << " visible=" << visible;
        if (!visible)
            return MWWorld::Ptr{};
        return actors[*selected];
    }
    std::optional<MWWorld::Ptr> acquireOblivionMeleeContact(MWBase::World& world,
        std::uint64_t actionId, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& selectedTarget, float reach)
    {
        return queryOblivionMeleeContact(world, actionId, attacker, selectedTarget, reach);
    }

    bool canReachOblivionMeleeTarget(MWBase::World& world, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& target, float reach, bool requireFacing)
    {
        if (target.isEmpty())
            return false; // Never enumerate substitutes for a missing selected target.
        const auto result = queryOblivionMeleeContact(world, std::nullopt, attacker, target, reach, requireFacing);
        return result && *result == target;
    }

    std::optional<OblivionPhysicalContactDeltas> prepareOblivionCounterContactDeltas(
        MWBase::World& world, std::uint64_t actionId, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& victim)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const auto player = world.getPlayerPtr();
        if (!service || attacker.isEmpty()
            || (attacker != player && attacker.getType() != ESM::REC_NPC_4
                && attacker.getType() != ESM::REC_CREA4)) return std::nullopt;
        const auto source = attacker == player ? ESM::FormKey::dynamic("player", 1)
            : attacker.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(source);
        if (!state || !state->mStrike || state->mStrike->mActionId != actionId
            || state->mStrike->mKind != ESM4::MeleeStrikeKind::Counter
            || !service->isMeleeContactPending(actionId, source)
            || service->getProcessAction(source) != ESM4::ProcessAction::AttackWindup) return std::nullopt;
        OblivionPhysicalContactDeltas deltas;
        if (victim.isEmpty()) return deltas; // A miss consumes phase1 without any draw or cost.
        if (victim == attacker || (victim != player && victim.getType() != ESM::REC_NPC_4
                && victim.getType() != ESM::REC_CREA4))
            return std::nullopt;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        auto& inventory = attacker.getClass().getInventoryStore(attacker);
        const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
        const bool hasWeapon = right != inventory.end() && right->getType() == ESM::REC_WEAP;
        const bool hasShield = left != inventory.end() && left->getType() == ESM::REC_ARMO
            && (left->get<ESM::Armor>()->mBase->mData.mType == ESM::Armor::Shield);
        const auto base = [&](std::uint8_t av) { return attacker == player ? service->getPlayerBaseValue(av)
            : service->getNonPlayerBaseValue(source, av, world.getStore()); };
        const ESM4::BlockMasteryInput mastery{base(ESM4::AV::Block), base(ESM4::AV::HandToHand), hasWeapon, hasShield};
        auto& targetInventory = victim.getClass().getInventoryStore(victim);
        const auto targetRight = targetInventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const bool targetHasWeapon = targetRight != targetInventory.end() && targetRight->getType() == ESM::REC_WEAP;
        const ESM4::Weapon* targetWeapon = nullptr;
        if (targetHasWeapon)
        {
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                world.getStore(), targetRight->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            targetWeapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
            if (!targetWeapon) return std::nullopt;
        }
        const ESM4::DisarmTargetWeaponInput target{targetHasWeapon,
            victim.getClass().getCreatureStats(victim).getDrawState() == DrawState::Weapon,
            targetWeapon && (targetWeapon->mFlags & ESM4::Rec_Persistent),
            victim == player && world.getGodModeState()};
        const auto draw = ESM4::combatRandomDraw(service->combatRandomState());
        const auto disarm = ESM4::blockMasteryDisarm(mastery, attacker.getType() != ESM::REC_CREA4, target,
            attacker.getClass().getCreatureStats(attacker).getDrawState() == DrawState::Weapon,
            draw.mValue % ESM4::RandomDraw::PercentileCount, ESM4::buildMasteryProcSettings(settings),
            ESM4::buildCombatMasterySettings(settings));
        if (disarm.mConsumesDraw) deltas.mRandomTransition = service->prepareCombatRandom(1);
        if (disarm.mTriggered)
        {
            deltas.mDisarms.push_back({victim, *targetRight});
        }
        if (!MWWorld::Game::prepareStaggerReaction(*nativeWorld, actionId, victim, deltas)) return std::nullopt;
        return deltas;
    }

    std::optional<OblivionDefensiveBlockConsequences> prepareOblivionDefensiveBlockConsequences(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& defender,
        OblivionPhysicalContactDeltas& deltas, bool cachedDispatch)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const auto player = world.getPlayerPtr();
        if (!service || attacker.isEmpty() || defender.isEmpty() || attacker == defender
            || (defender != player && defender.getType() != ESM::REC_NPC_4
                && defender.getType() != ESM::REC_CREA4)
            || (!cachedDispatch && !oblivionBlockingPosture(world, defender)) || deltas.mVictimCounterRequested || deltas.mVictimCounter)
            return std::nullopt;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        auto& inventory = defender.getClass().getInventoryStore(defender);
        const auto retained = [&](const auto& slot) {
            return slot != inventory.end()
                && std::none_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                    return change.mOwner == defender && change.mItem == *slot
                        && change.mBreakDisposition != OblivionWeaponBreakDisposition::None;
                });
        };
        const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
        const bool hasWeapon = retained(right) && right->getType() == ESM::REC_WEAP;
        const bool hasShield = retained(left) && left->getType() == ESM::REC_ARMO
            && left->get<ESM::Armor>()->mBase->mData.mType == ESM::Armor::Shield;
        const auto key = defender == player ? ESM::FormKey::dynamic("player", 1) : defender.getCellRef().getFormKey();
        const auto base = [&](std::uint8_t av) { return defender == player ? service->getPlayerBaseValue(av)
            : service->getNonPlayerBaseValue(key, av, world.getStore()); };
        const ESM4::BlockMasteryInput input{base(ESM4::AV::Block), base(ESM4::AV::HandToHand), hasWeapon, hasShield};
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const bool master = hasWeapon || hasShield
            ? hasShield && ESM4::combatMastery(input.mBlock, mastery) >= ESM4::CombatMastery::Master
            : ESM4::combatMastery(input.mHandToHand, mastery) >= ESM4::CombatMastery::Master;
        const auto draw = ESM4::combatRandomDraw(deltas.mRandomTransition
            ? deltas.mRandomTransition->mNextState : service->combatRandomState());
        const auto proc = ESM4::blockMasteryStagger(input, draw.mValue % ESM4::RandomDraw::PercentileCount,
            ESM4::buildMasteryProcSettings(settings), mastery);
        if (!proc.mConsumesDraw) return OblivionDefensiveBlockConsequences{};
        if (attacker != player && attacker.getType() != ESM::REC_NPC_4
            && attacker.getType() != ESM::REC_CREA4)
            return std::nullopt;
        const bool stagger = (deltas.mVictimReaction
            && deltas.mVictimReaction->mKind == ESM4::MeleeReactionKind::Stagger)
            || service->getProcessAction(key) == ESM4::ProcessAction::Stagger;
        if ((deltas.mVictimReaction && !stagger) || deltas.mAttackerReaction || !deltas.mDisarms.empty())
            return std::nullopt;
        const auto random = service->prepareCombatRandom((deltas.mRandomTransition ? deltas.mRandomTransition->mDraws : 0) + 1);
        if (random.mNextState != draw.mNextState) return std::nullopt;
        auto candidate = deltas;
        candidate.mRandomTransition = random;
        // Stagger owns the action slot until it completes.
        candidate.mVictimCounterRequested = proc.mTriggered && !stagger;
        if (master && !proc.mTriggered)
        {
            // Check Counter first even at Master rank.
            auto& targetInventory = attacker.getClass().getInventoryStore(attacker);
            const auto targetRight = targetInventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            const bool targetHasWeapon = targetRight != targetInventory.end()
                && targetRight->getType() == ESM::REC_WEAP
                && std::none_of(candidate.mConditionChanges.begin(), candidate.mConditionChanges.end(),
                    [&](const auto& change) {
                        return change.mOwner == attacker && change.mItem == *targetRight
                            && change.mBreakDisposition != OblivionWeaponBreakDisposition::None;
                    });
            const ESM4::Weapon* targetWeapon = nullptr;
            if (targetHasWeapon)
            {
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                    world.getStore(), targetRight->getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                targetWeapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
                if (!targetWeapon) return std::nullopt;
            }
            const ESM4::DisarmTargetWeaponInput target{targetHasWeapon,
                attacker.getClass().getCreatureStats(attacker).getDrawState() == DrawState::Weapon,
                targetWeapon && (targetWeapon->mFlags & ESM4::Rec_Persistent),
                attacker == player && world.getGodModeState()};
            const auto next = ESM4::combatRandomDraw(random.mNextState);
            const auto disarm = ESM4::blockMasteryDisarm(input, defender.getType() != ESM::REC_CREA4, target,
                defender.getClass().getCreatureStats(defender).getDrawState() == DrawState::Weapon,
                next.mValue % ESM4::RandomDraw::PercentileCount, ESM4::buildMasteryProcSettings(settings), mastery);
            if (disarm.mConsumesDraw)
            {
                const auto combined = service->prepareCombatRandom(random.mDraws + 1);
                if (combined.mNextState != next.mNextState) return std::nullopt;
                candidate.mRandomTransition = combined;
            }
            if (disarm.mTriggered)
            {
                candidate.mDisarms.push_back({attacker, *targetRight});
            }
        }
        deltas = std::move(candidate);
        return OblivionDefensiveBlockConsequences{proc.mTriggered};
    }

    std::optional<bool> prepareOblivionSidePowerConsequences(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        ESM4::MeleeStrikeKind kind, OblivionPhysicalContactDeltas& deltas)
    {
        if (kind != ESM4::MeleeStrikeKind::LeftPower && kind != ESM4::MeleeStrikeKind::RightPower)
            return false;
        const auto player = world.getPlayerPtr();
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(&world);
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || attacker.isEmpty() || victim.isEmpty() || attacker == victim
            || !deltas.mOrdinaryHitArguments) return std::nullopt;
        const auto& raw = *deltas.mOrdinaryHitArguments;
        if (!raw.mDamagePath || (attacker != player && attacker.getType() != ESM::REC_NPC_4)) return false;
        if (!ESM4::WeaponType::isMeleeSkill(raw.mUsedSkill)) return std::nullopt;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const auto victimKey = victim == player ? ESM::FormKey::dynamic("player", 1) : victim.getCellRef().getFormKey();
        const auto hand = victim == player ? service->getPlayerBaseValue(ESM4::AV::HandToHand)
            : service->getNonPlayerBaseValue(victimKey, ESM4::AV::HandToHand, world.getStore());
        if (raw.mBlockAbsorbedFraction > 0
            || (raw.mBareHandBlock && ESM4::combatMastery(hand, mastery) >= ESM4::CombatMastery::Journeyman)) return false;
        auto& inventory = victim.getClass().getInventoryStore(victim);
        const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const bool armed = right != inventory.end() && right->getType() == ESM::REC_WEAP
            && std::none_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                return change.mOwner == victim && change.mItem == *right
                    && change.mBreakDisposition != OblivionWeaponBreakDisposition::None;
            }) && std::none_of(deltas.mDisarms.begin(), deltas.mDisarms.end(), [&](const auto& drop) {
                return drop.mOwner == victim && drop.mItem == *right;
            });
        const ESM4::Weapon* weapon = nullptr;
        if (armed)
        {
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), right->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            weapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
            if (!weapon) return std::nullopt;
        }
        const auto source = attacker == player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        const auto baseSkill = attacker == player ? service->getPlayerBaseValue(raw.mUsedSkill)
            : service->getNonPlayerBaseValue(source, raw.mUsedSkill, world.getStore());
        const auto draw = ESM4::combatRandomDraw(deltas.mRandomTransition
            ? deltas.mRandomTransition->mNextState : service->combatRandomState());
        const auto proc = ESM4::sidePowerDisarm(baseSkill,
            kind == ESM4::MeleeStrikeKind::LeftPower ? ESM4::MasteryAttack::Left : ESM4::MasteryAttack::Right, true,
            {armed, victim.getClass().getCreatureStats(victim).getDrawState() == DrawState::Weapon,
                weapon && (weapon->mFlags & ESM4::Rec_Persistent), victim == player && world.getGodModeState()},
            attacker.getClass().getCreatureStats(attacker).getDrawState() == DrawState::Weapon,
            draw.mValue % ESM4::RandomDraw::PercentileCount, ESM4::buildMasteryProcSettings(settings), mastery);
        auto candidate = deltas;
        if (proc.mConsumesDraw)
            candidate.mRandomTransition = service->prepareCombatRandom(
                (deltas.mRandomTransition ? deltas.mRandomTransition->mDraws : 0) + 1);
        if (proc.mTriggered)
        {
            candidate.mDisarms.push_back({victim, *right});
            candidate.mKnockback.reset();
        }
        deltas = std::move(candidate);
        return proc.mTriggered;
    }

    void emitOblivionMeleeHitSounds(MWBase::World& world, std::uint64_t action,
        const MWWorld::Ptr& attacker, const OblivionOrdinaryContactResult& contact)
    {
        if (!contact.mHitSounds) return;
        const auto actor = attacker == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : attacker.getCellRef().getFormKey();
        for (const auto editorId : *contact.mHitSounds)
        {
            if (editorId.empty()) continue;
            if (const auto* sound = MWSound::resolveNativeAnimationSound(world.getStore(), editorId))
            {
                const auto manager = MWBase::Environment::get().getSoundManager();
                const bool played = contact.mHitSoundPosition
                    ? manager->playSound3D(osg::Vec3f((*contact.mHitSoundPosition)[0], (*contact.mHitSoundPosition)[1],
                          (*contact.mHitSoundPosition)[2]), sound->mId, 1.f, 1.f) != nullptr
                    : manager->playSound3D(contact.mVictim, sound->mId, 1.f, 1.f) != nullptr;
                Log(Debug::Verbose) << "M15 melee hit sound requested: actor=" << actor.serialize()
                    << " id=" << action << " sound=" << editorId << " played=" << played;
            }
        }
    }

    namespace
    {
        void dispatchCommittedMeleeHit(MWWorld::World& world, const MWWorld::Ptr& attacker,
            const MWWorld::Ptr& victim, const ESM::FormKey& weapon)
        {
            if (victim.isEmpty()) return;
            if (victim == world.getPlayerPtr())
                Oblivion::Gamepad::vibrate(Oblivion::Gamepad::Feedback::Hit);
            else if (attacker == world.getPlayerPtr())
                Oblivion::Gamepad::vibrate(Oblivion::Gamepad::Feedback::Strike);
            const bool npc = victim.getType() == ESM::REC_NPC_4;
            bool provokedIdleDefender = false;
            if (auto* combat = MWMechanics::combatService(world); combat && attacker == world.getPlayerPtr()
                && (npc || victim.getType() == ESM::REC_CREA4) && victim.getRefData().isEnabled()
                && attacker.getRefData().isEnabled() && victim.getCellRef().getCount() > 0)
            {
                const auto source = ESM::FormKey::dynamic("player", 1);
                const auto target = ESM4::runtimeReferenceKey(victim.getCellRef().getFormKey());
                const auto* sourceLife = combat->findActorLife(source);
                const auto* targetLife = combat->findActorLife(target);
                if (sourceLife && targetLife && sourceLife->mPhase == ESM4::ActorLifePhase::Alive
                    && targetLife->mPhase == ESM4::ActorLifePhase::Alive
                    && !MWWorld::Game::hasCombatController(world, target).value_or(false)
                    && (!npc || !MWWorld::Game::getIgnoreFriendlyHits(world, target).value_or(false))
                    && combat->getNonPlayerIntegerValue(victim, ESM4::AV::Confidence) > 0)
                {
                    // An idle defender needs a controller before OnHit so an
                    // authored StopCombat or redirect can override provocation.
                    provokedIdleDefender = MWWorld::Game::executeStartCombat(world, victim, attacker)
                        && MWWorld::Game::isCombatTarget(world, target, source).value_or(false);
                    if (provokedIdleDefender && npc)
                        MWWorld::recordOblivionProvocation(world, victim);
                    if (provokedIdleDefender)
                        Log(Debug::Info) << "M15 idle " << (npc ? "NPC" : "Creature")
                                         << " provoked: actor=" << target.serialize()
                                         << " target=" << source.serialize();
                }
            }
            if (auto* scripts = MWWorld::scriptHost(world))
                scripts->dispatchWeaponHit(victim, attacker, weapon);
            if (provokedIdleDefender) return; // Keep the script's resulting controller state.

            // A committed attack on the controller's intended opponent is a
            // hostile act. Let a surviving native defender acquire that actor
            // through the same production combat controller. Resolve this after
            // OnHit: an authored Kill or StopCombat may change the live context.
            // Player intervention in an existing fight is hostile as well;
            // Player input never needs an AI controller. A scripted StopCombat
            // still takes precedence. Graph membership alone is insufficient.
            if (victim == world.getPlayerPtr() || attacker.isEmpty()
                || !victim.getRefData().isEnabled() || !attacker.getRefData().isEnabled()
                || victim.getCellRef().getCount() == 0 || attacker.getCellRef().getCount() == 0
                || (!npc && victim.getType() != ESM::REC_CREA4))
                return;
            auto* combat = MWMechanics::combatService(world);
            if (!combat) return;
            const auto source = attacker == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                : ESM4::runtimeReferenceKey(attacker.getCellRef().getFormKey());
            const auto target = ESM4::runtimeReferenceKey(victim.getCellRef().getFormKey());
            const auto* sourceLife = combat->findActorLife(source);
            const auto* targetLife = combat->findActorLife(target);
            // Scripted receivers with IgnoreFriendlyHits can bypass escalation.
            const bool playerIntervened = attacker == world.getPlayerPtr()
                && MWWorld::Game::hasCombatController(world, target).value_or(false)
                && (!npc || !MWWorld::Game::getIgnoreFriendlyHits(world, target).value_or(false));
            if (!sourceLife || !targetLife || sourceLife->mPhase != ESM4::ActorLifePhase::Alive
                || targetLife->mPhase != ESM4::ActorLifePhase::Alive
                || !(MWWorld::Game::isCombatTarget(world, source, target).value_or(false)
                    || playerIntervened)
                || MWWorld::Game::isCombatTarget(world, target, source).value_or(false)
                || combat->getNonPlayerIntegerValue(victim, ESM4::AV::Confidence) <= 0) // Confidence: do not force a coward to fight.
                return;
            if (MWWorld::Game::executeStartCombat(world, victim, attacker)
                && MWWorld::Game::isCombatTarget(world, target, source).value_or(false))
                Log(Debug::Info) << "M15 hostile-hit combat response: actor=" << target.serialize()
                                 << " target=" << source.serialize();
        }
    }

    std::optional<OblivionOrdinaryContactResult> commitOblivionMeleeContact(
        MWBase::World& world, std::uint64_t actionId,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& selectedTarget,
        float reach, float weaponWeight, float normalizedDifficulty, bool sneaking)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || attacker.isEmpty())
            return std::nullopt;
        const auto actor = attacker == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : attacker.getCellRef().getFormKey();
        if (!service->isMeleeContactPending(actionId, actor))
            return std::nullopt;
        const auto& strike = *service->findMeleeState(actor)->mStrike;
        const auto kind = strike.mKind;
        const auto strikeWeapon = strike.mWeaponBase;
        const bool creature = attacker.getType() == ESM::REC_CREA4;
        if (kind == ESM4::MeleeStrikeKind::Counter)
        {
            std::vector<const ESM4::GameSetting*> settings;
            std::set<ESM::FormId> seen;
            for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
                if (seen.insert(setting.mId).second)
                    settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
            const float placed = attacker.getCellRef().getScale();
            osg::Vec3f scale(placed, placed, placed);
            attacker.getClass().adjustScale(attacker, scale, true);
            const float counterReach = ESM4::weaponMeleeReach(1.f, scale.z(), ESM4::buildMeleeReachSettings(settings));
            const auto contact = acquireOblivionMeleeContact(world, actionId, attacker, {}, counterReach);
            if (!contact) return std::nullopt;
            const auto deltas = prepareOblivionCounterContactDeltas(world, actionId, attacker, *contact);
            if (!deltas) return std::nullopt;
            OblivionOrdinaryContactResult result{*contact};
            if (!contact->isEmpty())
            {
                auto& inventory = attacker.getClass().getInventoryStore(attacker);
                if (const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
                    left != inventory.end() && left->getType() == ESM::REC_ARMO)
                {
                    const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), left->getCellRef().getRefId());
                    const auto* form = id.getIf<ESM::FormId>();
                    const auto* shield = form ? world.getStore().get<ESM4::Armor>().search(*form) : nullptr;
                    if (!shield || !(shield->mArmorFlags & ESM4::Armor::TES4_Shield)) return std::nullopt;
                    result.mHitSounds = ESM4::nativeNpcMeleeHitSounds({-1, -1,
                        (shield->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) ? 1 : 0});
                }
            }
            auto prepared = MWWorld::Game::preparePhysicalContact(*nativeWorld, actionId, attacker, *contact, *deltas);
            if (!prepared || !prepared->commit()) return std::nullopt;
            result.mRandomDraws = prepared->randomDraws();
            dispatchCommittedMeleeHit(*nativeWorld, attacker, *contact, {});
            return result;
        }
        // Directional mastery contacts use the owned Player/NPC phase path.
        if (kind > ESM4::MeleeStrikeKind::StandingPower
            && kind != ESM4::MeleeStrikeKind::LeftPower && kind != ESM4::MeleeStrikeKind::RightPower
            && kind != ESM4::MeleeStrikeKind::ForwardPower && kind != ESM4::MeleeStrikeKind::BackwardPower)
            return std::nullopt;
        const bool power = kind >= ESM4::MeleeStrikeKind::StandingPower;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const float cost = ESM4::attackFatigueCost(weaponWeight, power && !creature,
            ESM4::buildAttackFatigueSettings(settings));
        const auto contact = acquireOblivionMeleeContact(world, actionId, attacker, selectedTarget, reach);
        if (!contact)
            return std::nullopt;
        const auto playerContact = world.getPlayerPtr();
        const bool longitudinalPower = kind == ESM4::MeleeStrikeKind::ForwardPower
            || kind == ESM4::MeleeStrikeKind::BackwardPower;
        const bool directionalPowerPair = longitudinalPower && !contact->isEmpty()
            && ((attacker == playerContact && contact->getType() == ESM::REC_NPC_4)
                || (attacker.getType() == ESM::REC_NPC_4 && *contact == playerContact));
        if (longitudinalPower && !contact->isEmpty() && !directionalPowerPair)
            return std::nullopt; // Remaining actor routes need the same complete effect owner.
        OblivionOrdinaryContactResult result{*contact, {0, 0}};
        std::int32_t soundWeaponType = -1;
        std::int32_t hitArmorClass = -1;
        float preArmorDamage = 0;
        bool blockAccepted = false;
        bool requestsAttackerRecoil = false;
        bool weaponBlockSound = false;
        bool enchantedSound = false;
        std::optional<ESM::FormKey> instantWeaponEffect;
        std::optional<ESM4::SpellEffect> equipmentDamage;
        bool observeEnchantment = false;
        float physicalHealth = 0, enchantmentHealth = 0;
        float sneakMultiplier = 1.f;
        OblivionPhysicalContactDeltas deltas{-cost, 0, 0, 0};
        if (!contact->isEmpty())
        {
            const auto* state = service->findMeleeState(actor);
            if (!state || !state->mStrike)
                return std::nullopt;
            if (state->mStrike->mWeaponBase.isNull())
            {
                const auto damage = resolveOblivionUnarmedMeleeContact(world, attacker,
                    *contact, normalizedDifficulty, sneaking, kind);
                if (!damage)
                    return std::nullopt;
                result.mImmune = damage->mImmune;
                sneakMultiplier = damage->mSneakMultiplier;
                physicalHealth = damage->mHealth;
                result.mDamage = {physicalHealth, damage->mFatigue};
                result.mBlockFatigueDebit = damage->mBlockFatigueDebit;
                result.mBlockAbsorbedFraction = damage->mBlockAbsorbedFraction;
                deltas.mOrdinaryHitArguments = damage->mHitArguments;
                blockAccepted = damage->mBlockAccepted;
                requestsAttackerRecoil = damage->mRequestsAttackerRecoil;
                weaponBlockSound = damage->mWeaponBlockSound;
                result.mHitSounds = damage->mBlockSounds;
                hitArmorClass = damage->mHitArmorClass;
                preArmorDamage = damage->mPreArmorDamage;
                deltas.mConditionChanges = damage->mVictimConditionChanges;
                deltas.mRandomTransition = damage->mRandomTransition;
                result.mArmorConditionWrites = static_cast<unsigned>(std::count_if(
                    damage->mVictimConditionChanges.begin(), damage->mVictimConditionChanges.end(),
                    [](const auto& change) { return change.mItem.getType() == ESM::REC_ARMO; }));
                result.mRandomDraws = damage->mRandomTransition ? damage->mRandomTransition->mDraws : 0;
            }
            else
            {
                auto& inventory = attacker.getClass().getInventoryStore(attacker);
                const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                if (equipped == inventory.end() || equipped->getType() != ESM::REC_WEAP)
                    return std::nullopt;
                const auto item = *equipped;
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                    world.getStore(), item.getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                if (!form || ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*form)
                    != state->mStrike->mWeaponBase)
                    return std::nullopt;
                const auto* weapon = world.getStore().get<ESM4::Weapon>().search(*form);
                if (!weapon || !ESM4::WeaponType::melee(weapon->mData.type))
                    return std::nullopt;
                soundWeaponType = static_cast<std::int32_t>(weapon->mData.type);
                auto condition = captureOblivionPhysicalConditionChange(attacker, item, 0);
                const auto damage = resolveOblivionWeaponMeleeContact(world, attacker,
                    *contact, item, normalizedDifficulty, sneaking, kind);
                if (!damage)
                    return std::nullopt;
                result.mImmune = damage->mImmune;
                sneakMultiplier = damage->mSneakMultiplier;
                result.mDamage = {damage->mHealth + damage->mEnchantmentHealth + damage->mPoisonHealth, 0};
                deltas.mVictimMagicka = -damage->mEnchantmentMagicka;
                deltas.mWeaponAbsorb = damage->mWeaponAbsorb;
                deltas.mPoisonUse = damage->mPoisonUse;
                deltas.mMeleeEnchantmentEffects = damage->mMeleeEnchantmentEffects;
                instantWeaponEffect = damage->mInstantWeaponEffect;
                equipmentDamage = damage->mEquipmentDamage;
                observeEnchantment = !weapon->mEnchantment.isZeroOrUnset();
                physicalHealth = damage->mHealth; enchantmentHealth = damage->mEnchantmentHealth;
                if (damage->mEnchantmentChargeChange)
                    deltas.mEnchantmentChargeChanges.push_back(*damage->mEnchantmentChargeChange);
                enchantedSound = damage->mEnchantedSound;
                result.mBlockFatigueDebit = damage->mBlockFatigueDebit;
                result.mBlockAbsorbedFraction = damage->mBlockAbsorbedFraction;
                deltas.mOrdinaryHitArguments = damage->mHitArguments;
                blockAccepted = damage->mBlockAccepted;
                requestsAttackerRecoil = damage->mRequestsAttackerRecoil;
                weaponBlockSound = damage->mWeaponBlockSound;
                result.mHitSounds = damage->mBlockSounds;
                hitArmorClass = damage->mHitArmorClass;
                result.mWeaponConditionAfterWear = damage->mConditionAfterWear;
                result.mArmorConditionWrites = static_cast<unsigned>(std::count_if(
                    damage->mVictimConditionChanges.begin(), damage->mVictimConditionChanges.end(),
                    [](const auto& change) { return change.mItem.getType() == ESM::REC_ARMO; }));
                result.mRandomDraws = damage->mRandomTransition ? damage->mRandomTransition->mDraws : 0;
                if (damage->mConditionAfterWear)
                {
                    condition.mCondition = *damage->mConditionAfterWear;
                    condition.mBreakDisposition = damage->mBreakDisposition;
                    deltas.mConditionChanges.push_back(std::move(condition));
                }
                deltas.mConditionChanges.insert(deltas.mConditionChanges.end(),
                    damage->mVictimConditionChanges.begin(), damage->mVictimConditionChanges.end());
                deltas.mRandomTransition = damage->mRandomTransition;
                preArmorDamage = damage->mPreArmorDamage;
            }
        }
        if (result.mImmune)
        {
            // Reject the hit before applying damage, wear or sound.
            const bool notify = attacker == playerContact;
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            if (notify && !windows) return std::nullopt;
            const auto message = notify ? Oblivion::resistedWeaponMessage(nativeWorld->getStore()) : std::string{};
            const OblivionPhysicalContactDeltas immune{-cost, 0};
            auto prepared = MWWorld::Game::preparePhysicalContact(*nativeWorld, actionId, attacker, *contact, immune);
            if (!prepared || !prepared->commit()) return std::nullopt;
            result.mHitSounds = std::array<std::string_view, 3>{};
            const auto victim = *contact == playerContact ? ESM::FormKey::dynamic("player", 1)
                : contact->getCellRef().getFormKey();
            Log(Debug::Verbose) << "M15 immune melee contact committed: actor=" << actor.serialize()
                << " id=" << actionId << " victim=" << victim.serialize()
                << " notified=" << notify;
            if (notify && !message.empty()) windows->messageBox(message);
            return result;
        }
        float reflected = 0;
        if (physicalHealth > 0)
        {
            // Sample the defender before this hit can break enchanted armor.
            const float percent = *contact == playerContact ? service->getPlayerValue(ESM4::AV::ReflectDamage)
                : service->getNonPlayerValue(*contact, ESM4::AV::ReflectDamage);
            reflected = ESM4::reflectedMeleeDamage(physicalHealth, percent);
            physicalHealth -= reflected;
            result.mDamage.mHealth -= reflected;
        }
        if (weaponBlockSound)
        {
            const auto& from = attacker.getRefData().getPosition();
            const auto& to = contact->getRefData().getPosition();
            std::array<float, 3> position;
            for (std::size_t i = 0; i < position.size(); ++i)
                position[i] = static_cast<float>((double(from.pos[i]) + to.pos[i]) * .5);
            result.mHitSoundPosition = position;
        }
        // Original armor-use tail runs for selected ARMO in the general-hit
        // sound path. Earlier weapon/shield block dispatch skips that tail,
        // even when the same contact still wears body armor.
        const int trainedArmor = !contact->isEmpty() && *contact == playerContact && !result.mHitSounds
                && hitArmorClass >= 0
            ? (hitArmorClass == 1 ? int(ESM4::AV::HeavyArmor) : int(ESM4::AV::LightArmor)) : -1;
        deltas.mVictimHealth = -result.mDamage.mHealth;
        if (!contact->isEmpty() && (*contact == world.getPlayerPtr() || contact->getType() == ESM::REC_NPC_4
                || contact->getType() == ESM::REC_CREA4)
            && !result.mHitSounds)
        {
            // Blocking wear can break the shield, so look it up again.
            result.mHitSounds = ESM4::nativeMeleeHitSounds({soundWeaponType, hitArmorClass, -1, false, enchantedSound},
                contact->getType() == ESM::REC_CREA4
                    ? std::optional<std::uint8_t>{contact->getRefData().getModelCollisionFlag() ? 1u : 0u}
                    : std::nullopt);
        }
        deltas.mVictimFatigue = -result.mDamage.mFatigue;
        deltas.mVictimBlockFatigue = -result.mBlockFatigueDebit;
        // NPC Hit responses observe the old friend-hit count; notification
        // follows reactions. The stationary enemy path owns both stages.
        // Low-Hand weapon blocks preserve full damage and defer the recoil
        // chance to the existing post-damage general-hit tail. These flags
        // were captured together by the numeric block preparation above.
        const bool generalHitBlock = blockAccepted && deltas.mOrdinaryHitArguments
            && deltas.mOrdinaryHitArguments->mActiveBlock
            && deltas.mOrdinaryHitArguments->mBareHandBlock
            && deltas.mOrdinaryHitArguments->mAttackerHasWeapon && !requestsAttackerRecoil;
        const bool playerNpcPair = !contact->isEmpty()
            && ((attacker == playerContact && contact->getType() == ESM::REC_NPC_4)
                || (attacker.getType() == ESM::REC_NPC_4 && *contact == playerContact));
        if (generalHitBlock && !playerNpcPair)
            return std::nullopt; // The complete NPC/NPC general-hit owner remains separate.
        const bool phased = !contact->isEmpty() && deltas.mOrdinaryHitArguments
            && (generalHitBlock || directionalPowerPair || (attacker != playerContact && attacker.getType() == ESM::REC_NPC_4
                    && *contact == playerContact)
                || MWWorld::Game::supportsEnemyHitNotification(*nativeWorld, attacker, *contact));
        // Blocked hits bypass the ordinary hit reaction.
        if (!phased && !contact->isEmpty() && (contact->getType() == ESM::REC_NPC_4 || contact->getType() == ESM::REC_CREA4)
            && result.mBlockAbsorbedFraction == 0 && !requestsAttackerRecoil
            && oblivionKnockedState(world, *contact) == 0
            && service->getNonPlayerIntegerValue(*contact, ESM4::AV::Speed) > 0)
        {
            const auto* physics = dynamic_cast<const MWPhysics::PhysicsSystem*>(world.getRayCasting());
            const auto* actorPhysics = physics ? physics->getActor(*contact) : nullptr;
            if (actorPhysics && actorPhysics->getCollisionMode())
            {
                const auto& from = attacker.getRefData().getPosition();
                const auto& to = contact->getRefData().getPosition();
                std::array<float, 3> delta;
                for (std::size_t i = 0; i < delta.size(); ++i)
                    delta[i] = to.pos[i] - from.pos[i];
                const auto targetKey = contact->getCellRef().getFormKey();
                deltas.mKnockback = OblivionKnockbackContact{delta, ESM4::combatBaseValue(preArmorDamage),
                    service->getNonPlayerBaseValue(targetKey, ESM4::AV::Fatigue, world.getStore()),
                    ESM4::buildKnockbackSettings(settings), ESM4::buildPhysicalCombatSettings(settings)};
            }
        }
        const bool blockHit = blockAccepted && !contact->isEmpty()
            && (*contact == world.getPlayerPtr() || contact->getType() == ESM::REC_NPC_4
                || contact->getType() == ESM::REC_CREA4);
        // A missed Counter can trigger recoil even if wear just broke the weapon.
        const bool attackerRecoil = blockHit && requestsAttackerRecoil
            && (attacker == world.getPlayerPtr() || attacker.getType() == ESM::REC_NPC_4
                || attacker.getType() == ESM::REC_CREA4);
        const int trainedSkill = attacker == playerContact && deltas.mVictimHealth < 0
                && deltas.mOrdinaryHitArguments
                && ESM4::WeaponType::isMeleeSkill(deltas.mOrdinaryHitArguments->mUsedSkill)
            ? deltas.mOrdinaryHitArguments->mUsedSkill : -1;
        // Original blocking-cost caller trains positive absorption, or an
        // accepted empty-hand block even at zero absorption. Use the cached
        // pre-wear equipment identity; item break can change the live slots.
        const bool trainedBlock = !contact->isEmpty() && *contact == playerContact && blockAccepted
            && (result.mBlockAbsorbedFraction > 0 || (deltas.mOrdinaryHitArguments
                && deltas.mOrdinaryHitArguments->mBareHandBlock));
        const auto finishCommittedContact = [&] {
            if (reflected > 0)
            {
                // Both hit paths have consumed the strike. Attribute one direct
                // health debit to the defender before OnHit can save or kill.
                // A second contact here would reflect recursively and train twice.
                const auto source = *contact == playerContact ? ESM::FormKey::dynamic("player", 1)
                    : ESM4::runtimeReferenceKey(contact->getCellRef().getFormKey());
                const bool essential = attacker.getClass().isEssential(attacker);
                const auto recovery = essential ? MWWorld::resolveOblivionEssentialRecoverySettings(world.getStore())
                                                : ESM4::EssentialRecoverySettings{};
                if (attacker == playerContact)
                    service->changePlayerHealth(world.getPlayer(), -reflected, source, essential, recovery,
                        MWWorld::resolveOblivionPlayerDynamicBaseSettings(world.getStore()), world.getGodModeState());
                else
                    service->changeNonPlayerHealth(attacker, -reflected, source, essential, recovery);
                Log(Debug::Verbose) << "TES4 reflected melee damage: actor=" << actor.serialize()
                                    << " id=" << actionId << " source=" << source.serialize()
                                    << " reflected=" << reflected << " retained=" << physicalHealth;
            }
            if (attacker == playerContact && result.mDamage.mHealth > 0)
                Oblivion::notifySneakAttack(sneakMultiplier);
            // A rejected contact must neither spend the charge nor release the player-designed effects.
            if (attacker == playerContact && !contact->isEmpty())
                for (const auto& change : deltas.mEnchantmentChargeChanges)
                    MWWorld::deliverWeaponStrike(*nativeWorld, change.mItem.getCellRef().getRefId(), *contact);
            // Train after the strike is consumed, before an OnHit callback can
            // save or change actors. Rejected contacts and misses grant no use.
            if (trainedSkill >= 0) MWWorld::Game::usePlayerSkill(*nativeWorld, trainedSkill, 0);
            if (trainedBlock) MWWorld::Game::usePlayerSkill(*nativeWorld, ESM4::AV::Block, 0);
            if (trainedArmor >= 0) MWWorld::Game::usePlayerSkill(*nativeWorld, trainedArmor, 0);
            if (equipmentDamage)
                MWWorld::damageEnchantedTargetEquipment(*nativeWorld, *contact, *equipmentDamage);
            if (instantWeaponEffect)
                if (auto* scripts = MWWorld::scriptHost(*nativeWorld))
                    scripts->dispatchInstantWeaponEffect(*instantWeaponEffect, *contact, attacker);
            if (deltas.mPoisonUse)
            {
                if (auto* scripts = MWWorld::scriptHost(*nativeWorld))
                    scripts->dispatchScriptedWeaponPoison(deltas.mPoisonUse->mExpectedPoison, *contact, attacker);
                Log(Debug::Info) << "TES4 weapon poison contact committed: poison="
                    << deltas.mPoisonUse->mExpectedPoison.serialize()
                    << " actor=" << actor.serialize() << " id=" << std::dec << actionId
                    << " physical_health_damage=" << physicalHealth
                    << " poison_health_damage=" << result.mDamage.mHealth - physicalHealth - enchantmentHealth
                    << " total_health_damage=" << result.mDamage.mHealth;
            }
            if (!observeEnchantment) return;
            const bool spent = !deltas.mEnchantmentChargeChanges.empty();
            Log(Debug::Verbose) << "M15 weapon enchantment contact: actor=" << actor.serialize()
                << " id=" << std::dec << actionId << " physical_health_damage=" << physicalHealth
                << " enchantment_health_damage=" << enchantmentHealth
                << " total_health_damage=" << result.mDamage.mHealth
                << " charge_written=" << static_cast<unsigned>(spent)
                << " charge_after=" << (spent ? deltas.mEnchantmentChargeChanges.front().mCharge : 0.f)
                << " absorb_speechcraft=" << (deltas.mMeleeEnchantmentEffects
                        ? deltas.mMeleeEnchantmentEffects->mSpeechcraft : 0.f)
                << " silence_duration=" << (deltas.mMeleeEnchantmentEffects
                        ? deltas.mMeleeEnchantmentEffects->mSilenceDuration : 0.f)
                << " enchantment_magicka_damage=" << -deltas.mVictimMagicka;
        };
        if (phased)
        {
            const auto draws = MWWorld::Game::commitPlayerNpcHit(*nativeWorld, actionId, attacker, *contact, deltas, [&] {
                emitOblivionMeleeHitSounds(world, actionId, attacker, result);
                result.mHitSoundsEmitted = true;
            });
            if (!draws) return std::nullopt;
            result.mRandomDraws = *draws;
            finishCommittedContact();
            // All contact continuations have published before a script can
            // Kill, change a quest, or save. The consumed strike owns once-only
            // dispatch, including after restore; misses have no struck script.
            dispatchCommittedMeleeHit(*nativeWorld, attacker, *contact, strikeWeapon);
            return result;
        }
        auto prepared = MWWorld::Game::preparePhysicalContact(*nativeWorld,
            actionId, attacker, *contact, deltas, blockHit, attackerRecoil);
        if (!prepared || !prepared->commit())
            return std::nullopt;
        result.mRandomDraws = prepared->randomDraws();
        finishCommittedContact();
        dispatchCommittedMeleeHit(*nativeWorld, attacker, *contact, strikeWeapon);
        return result;
    }

    std::optional<OblivionOrdinaryContactResult> commitOblivionOrdinaryMeleeContact(
        MWBase::World& world, std::uint64_t actionId, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& selectedTarget, float reach, float weaponWeight,
        float normalizedDifficulty, bool sneaking)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || attacker.isEmpty()) return std::nullopt;
        const auto actor = attacker == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : attacker.getCellRef().getFormKey();
        if (!service->isOrdinaryMeleeContactPending(actionId, actor)) return std::nullopt;
        return commitOblivionMeleeContact(world, actionId, attacker, selectedTarget,
            reach, weaponWeight, normalizedDifficulty, sneaking);
    }

    bool oblivionBlockingPosture(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        return ESM4::nativeBlockingPosture(oblivionProcessAction(world, actor));
    }

    bool oblivionParalyzed(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty())
            throw std::invalid_argument("native paralysis query requires a native actor");
        const bool player = actor == world.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native paralysis query requires a native actor");
        if (player)
            service->getPlayerValue(ESM4::AV::Health);
        else
            service->getNonPlayerValue(actor, ESM4::AV::Health);
        return service->getProcessParalysis(player ? ESM::FormKey::dynamic("player", 1)
            : actor.getCellRef().getFormKey()) != 0;
    }

    std::int8_t oblivionKnockedState(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty())
            throw std::invalid_argument("native knocked query requires a native actor");
        const bool player = actor == world.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native knocked query requires a native actor");
        // Resolve and validate the actual actor/base binding without importing
        // a shared animation flag or modifying its actor-value projection.
        if (player)
            service->getPlayerValue(ESM4::AV::Health);
        else
            service->getNonPlayerValue(actor, ESM4::AV::Health);
        return service->getProcessKnockedState(player ? ESM::FormKey::dynamic("player", 1)
            : actor.getCellRef().getFormKey());
    }

    static ESM4::HandToHandDamage handDamage(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr* victim)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || attacker.isEmpty())
            throw std::invalid_argument("native hand contact requires a native attacker");
        const bool player = attacker == world.getPlayerPtr();
        if (!player && attacker.getType() != ESM::REC_NPC_4)
            throw std::invalid_argument("native hand contact requires a Player or NPC attacker");
        const auto integer = [&](std::uint8_t index) {
            return player ? service->getPlayerIntegerValue(index)
                : service->getNonPlayerIntegerValue(attacker, index);
        };
        const auto key = player ? ESM::FormKey::dynamic("player", 1)
            : attacker.getCellRef().getFormKey();
        // Unarmed damage uses integer stats and floored base Fatigue.
        const ESM4::HandToHandContactInput input{integer(ESM4::AV::HandToHand), integer(ESM4::AV::Luck), integer(0),
            player ? service->getPlayerValue(ESM4::AV::Fatigue) : service->getNonPlayerValue(attacker, ESM4::AV::Fatigue),
            player ? service->getPlayerBaseValue(ESM4::AV::Fatigue)
                : service->getNonPlayerBaseValue(key, ESM4::AV::Fatigue, world.getStore()),
            victim ? std::optional(oblivionKnockedState(world, *victim)) : std::nullopt};
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        return ESM4::handToHandContactDamage(input, ESM4::buildHandToHandSettings(settings),
            ESM4::buildPhysicalCombatSettings(settings));
    }

    ESM4::HandToHandDamage oblivionHandToHandContactDamage(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim)
    {
        return handDamage(world, attacker, &victim);
    }

    float oblivionPlayerHandDamage(MWBase::World& world)
    {
        return handDamage(world, world.getPlayerPtr(), nullptr).mHealth;
    }

    ESM4::HandToHandDamage oblivionCreatureNaturalContactDamage(
        MWBase::World& world, const MWWorld::Ptr& attacker)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || attacker.isEmpty() || attacker.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native natural contact requires a Creature attacker");
        // Resolve the actual binding before reading form inputs. The native
        // TESCreature damage getter recalculates PCLevelOffset scaling on each
        // query; the construction-time shared damage projection is insufficient.
        const float current = service->getNonPlayerValue(attacker, ESM4::AV::Fatigue);
        const auto key = attacker.getCellRef().getFormKey();
        const auto& values = *service->findActorValues(key);
        const auto* record = world.getStore().search<ESM4::Creature>(values.mBase);
        if (!record)
            throw std::invalid_argument("native natural contact lacks its winning Creature form");
        std::optional<std::uint16_t> playerLevel;
        const auto* savedBase = service->findActorBase(values.mBase);
        const auto* levelOverride = savedBase && savedBase->mLevel ? &*savedBase->mLevel : nullptr;
        if (MWWorld::oblivionActorLevelConfig(record->mBaseConfig.tes4, levelOverride).flags & ESM4::Creature::TES4_PCLevelOffset)
        {
            const auto player = world.getPlayerPtr();
            if (player.isEmpty())
                throw std::invalid_argument("scaled natural contact requires the native Player");
            const int level = player.getClass().getCreatureStats(player).getLevel();
            if (level < 1 || level > std::numeric_limits<std::uint16_t>::max())
                throw std::invalid_argument("scaled natural contact has invalid Player level");
            playerLevel = static_cast<std::uint16_t>(level);
        }
        const auto base = MWWorld::resolveOblivionActorBaseStats(world.getStore(), values.mBase, playerLevel, levelOverride);
        if (!base.mNaturalDamage)
            throw std::invalid_argument("native Creature lacks its damage word");
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        const float ratio = ESM4::combatFatigueRatio(current,
            service->getNonPlayerBaseValue(key, ESM4::AV::Fatigue, world.getStore()));
        const auto damage = ESM4::creatureNaturalDamage(*base.mNaturalDamage, ratio,
            ESM4::buildPhysicalCombatSettings(settings));
        return {static_cast<float>(damage), 0};
    }

    namespace
    {
        bool creatureHasUnresolvedContactSpells(const MWWorld::World& world,
            const OblivionCombatService& service, const MWWorld::Ptr& actor)
        {
            if (actor.isEmpty() || actor.getType() != ESM::REC_CREA4)
                return false;
            const auto key = actor.getCellRef().getFormKey();
            const auto* values = service.findActorValues(key);
            if (!values) return true;
            const auto& store = world.getStore();
            const auto sources = MWWorld::resolveOblivionCreatureContactSpellSources(store, values->mBase);
            if (!sources) return true;
            const auto abilities = MWWorld::resolveOblivionCreaturePassiveAbilityInputs(store, values->mBase);
            if (!abilities) return true;
            const auto* scripts = MWWorld::scriptHost(world);
            for (const auto& ability : *abilities)
            {
                if (scripts && scripts->isActorSpellRemoved(key, ability.mSpell))
                    continue;
                if (!values->mPassiveAbilities) return true;
                const auto owned = std::find_if(values->mPassiveAbilities->begin(), values->mPassiveAbilities->end(),
                    [&](const auto& entry) { return entry.mSpell == ability.mSpell; });
                if (owned == values->mPassiveAbilities->end() || owned->mSpellType != ESM4::SpellData::Ability
                    || owned->mEffects.size() != ability.mEffects.size()) return true;
                for (std::size_t i = 0; i < ability.mEffects.size(); ++i)
                {
                    const auto& expected = ability.mEffects[i];
                    const auto& applied = owned->mEffects[i];
                    if (applied.mEffectIndex != expected.mEffectIndex || applied.mCode != expected.mCode
                        || applied.mActorValue != expected.mValues.mActorValue
                        || applied.mInitialMagnitude != expected.mValues.mMagnitude) return true;
                    const float signedMagnitude = expected.mFlags & ESM4::EffectProfile::Detrimental
                        ? -expected.mValues.mMagnitude : expected.mValues.mMagnitude;
                    if (!ESM4::valueModifierRequiresCurrent(static_cast<std::uint8_t>(applied.mActorValue),
                            applied.mCode, signedMagnitude) && applied.mStoredMagnitude != signedMagnitude)
                        return true;
                }
            }
            if (sources->empty()) return false; // No leveled contact spell requires a selection snapshot.
            if (!values->mLeveledContactSpells) return true; // Unknown legacy selection must not reroll here.
            return std::any_of(values->mLeveledContactSpells->begin(), values->mLeveledContactSpells->end(),
                [&](const auto& selected) {
                    return std::none_of(sources->begin(), sources->end(), [&](const auto& source) {
                        return source.mList->containsSpell(selected);
                    });
                });
        }

        bool creatureUsesDefaultWeaponHitSound(const MWWorld::ESMStore& store, const MWWorld::Ptr& actor)
        {
            // Follow sound links until a creature provides its own sounds.
            constexpr std::uint32_t ownSounds = 0x100;
            const auto* record = actor.get<ESM4::Creature>()->mBase;
            std::set<ESM::FormKey> seen;
            while (!(record->mBaseConfig.tes4.flags & ownSounds))
            {
                if (!record->mSounds.empty())
                    return false; // Mixed local/inherited union load precedence is unreviewed.
                if (record->mSoundBaseKey.isNull())
                    return true;
                if (!seen.insert(record->mSoundBaseKey).second)
                    throw std::invalid_argument("cyclic native Creature sound inheritance");
                record = store.search<ESM4::Creature>(record->mSoundBaseKey);
                if (!record)
                    throw std::invalid_argument("missing native Creature sound inheritance base");
            }
            if (!record->mSoundBaseKey.isNull())
                return false;
            return std::none_of(record->mSounds.begin(), record->mSounds.end(), [](const auto& sound) {
                return sound.mType == ESM4::Creature::SoundType::Weapon;
            });
        }

        float contactPowerMultiplier(MWBase::World& world, OblivionCombatService& service,
            const MWWorld::Ptr& attacker, std::uint8_t skill, ESM4::MeleeStrikeKind kind,
            std::span<const ESM4::GameSetting* const> settings)
        {
            if (kind < ESM4::MeleeStrikeKind::StandingPower) return 1.f;
            if (kind > ESM4::MeleeStrikeKind::RightPower)
                throw std::invalid_argument("invalid native power contact kind");
            const auto current = attacker == world.getPlayerPtr() ? service.getPlayerIntegerValue(skill)
                : service.getNonPlayerIntegerValue(attacker, skill);
            const auto direction = static_cast<ESM4::PowerAttackDirection>(
                static_cast<unsigned>(kind) - static_cast<unsigned>(ESM4::MeleeStrikeKind::StandingPower));
            return ESM4::powerAttackMultiplier(current, direction, ESM4::buildPowerAttackSettings(settings),
                ESM4::buildCombatMasterySettings(settings));
        }

        struct PreparedArmorWear
        {
            std::vector<OblivionPhysicalConditionChange> mConditions;
            std::optional<OblivionCombatRandomTransition> mRandom;
            std::int32_t mHitArmorClass = -1;
        };

        std::optional<PreparedArmorWear> prepareOrdinaryArmorWear(MWBase::World& world,
            OblivionCombatService& service, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim, float incoming,
            float absorbedFraction, std::span<const ESM4::GameSetting* const> settings,
            std::span<const OblivionPhysicalConditionChange> prior = {}, std::optional<float> adjustedWear = {});

        struct PreparedBlock
        {
            float mRemaining;
            float mFraction = 0;
            float mDebit = 0;
            bool mAccepted = false;
            bool mUnarmed = true;
            bool mActiveBlock = false;
            bool mBareHandBlock = false;
            bool mWeaponBlockSound = false;
            bool mRequestsAttackerRecoil = false;
            std::optional<std::array<std::string_view, 3>> mSounds{};
            std::vector<OblivionPhysicalConditionChange> mConditions{};
        };

        ESM4::SneakAttackResult contactSneakAttack(MWWorld::World& world,
            const OblivionCombatService& service, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
            bool sneaking, std::int32_t weaponType, std::span<const ESM4::GameSetting* const> settings)
        {
            const bool player = attacker == world.getPlayerPtr();
            if (!sneaking || (!player && attacker.getType() != ESM::REC_NPC_4))
                return {};

            const auto* ai = MWMechanics::packageService(world);
            if (!ai || !world.getRayCasting())
                return {};
            const auto detection = ai->detection(victim, attacker);
            if (!detection.mSignedAwareness)
                return {};

            constexpr std::uint8_t sneakSkill = 31;
            const auto playerKey = ESM::FormKey::dynamic("player", 1);
            const auto attackerKey = player ? playerKey : attacker.getCellRef().getFormKey();
            const auto victimKey = victim == world.getPlayerPtr() ? playerKey : victim.getCellRef().getFormKey();
            const auto skill = player ? service.getPlayerBaseValue(sneakSkill)
                : service.getNonPlayerBaseValue(attackerKey, sneakSkill, world.getStore());
            return ESM4::sneakAttack({skill, weaponType, *detection.mSignedAwareness, true, true,
                world.isSwimming(attacker), MWWorld::Game::isCombatTarget(world, victimKey, attackerKey).value_or(false)},
                ESM4::buildSneakAttackSettings(settings), ESM4::buildCombatMasterySettings(settings));
        }

        OblivionWeaponBreakDisposition weaponBreakDisposition(MWBase::World& world,
            const OblivionCombatService& service, const MWWorld::Ptr& actor, const ESM4::Weapon& weapon)
        {
            const bool player = actor == world.getPlayerPtr();
            const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
            const auto* values = service.findActorValues(key);
            if (!values) throw std::logic_error("native weapon break has no actor authority");
            if (values->mProcess != ESM4::ActorValueProcess::Active
                || actor.getClass().getCreatureStats(actor).getDrawState() != DrawState::Weapon)
                return OblivionWeaponBreakDisposition::None;
            return player || (weapon.mFlags & ESM4::Rec_Persistent)
                ? OblivionWeaponBreakDisposition::Unequip : OblivionWeaponBreakDisposition::Drop;
        }

        OblivionWeaponBreakDisposition shieldBreakDisposition(MWBase::World& world,
            const OblivionCombatService& service, const MWWorld::Ptr& actor, const ESM4::Armor& shield)
        {
            const bool player = actor == world.getPlayerPtr();
            const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
            const auto* values = service.findActorValues(key);
            if (!values) throw std::logic_error("native shield break has no actor authority");
            // Shield use depends on the worn slot even with a sheathed weapon.
            if (values->mProcess != ESM4::ActorValueProcess::Active)
                return OblivionWeaponBreakDisposition::None;
            return player || (shield.mFlags & ESM4::Rec_Persistent)
                ? OblivionWeaponBreakDisposition::Unequip : OblivionWeaponBreakDisposition::Drop;
        }

        std::optional<PreparedBlock> prepareOrdinaryBlock(MWBase::World& world,
            OblivionCombatService& service, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
            float remaining, std::int32_t attackerWeaponType, std::span<const ESM4::GameSetting* const> settings,
            bool enchantedSound = false, bool bypassBlock = false)
        {
            PreparedBlock result{remaining};
            if (bypassBlock || !oblivionBlockingPosture(world, victim) || oblivionParalyzed(world, victim))
                return result;
            // Cache equipment before checking facing.
            auto& inventory = victim.getClass().getInventoryStore(victim);
            MWWorld::Ptr item;
            bool hasShield = false;
            if (auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
                left != inventory.end() && left->getType() == ESM::REC_ARMO)
            {
                item = *left;
                hasShield = true;
            }
            else if (auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                right != inventory.end() && right->getType() == ESM::REC_WEAP)
                item = *right;
            result.mActiveBlock = true;
            result.mBareHandBlock = item.isEmpty();
            const auto& from = attacker.getRefData().getPosition();
            const auto& to = victim.getRefData().getPosition();
            const float dx = from.pos[0] - to.pos[0];
            const float dy = from.pos[1] - to.pos[1];
            if (!ESM4::combatHitCone(to.rot[2], std::atan2(dx, dy),
                    ESM4::buildCombatHitConeAngle(settings)).mInside)
                return result;
            const ESM4::Armor* shield = nullptr;
            const ESM4::Weapon* weapon = nullptr;
            if (!item.isEmpty())
            {
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                if (hasShield)
                {
                    shield = form ? world.getStore().get<ESM4::Armor>().search(*form) : nullptr;
                    if (!shield || !(shield->mArmorFlags & ESM4::Armor::TES4_Shield))
                        throw std::invalid_argument("native blocking shield has no winning shield definition");
                }
                else
                {
                    weapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
                    if (!weapon || !ESM4::WeaponType::melee(weapon->mData.type))
                        return std::nullopt;
                }
            }
            const auto equipment = shield ? ESM4::BlockEquipment::Shield
                : weapon ? ESM4::BlockEquipment::Weapon : ESM4::BlockEquipment::Unarmed;
            const auto disposition = ESM4::blockContactDisposition(
                {true, false, false, true, equipment, attackerWeaponType >= 0, false});
            const bool player = victim == world.getPlayerPtr();
            const auto key = player ? ESM::FormKey::dynamic("player", 1) : victim.getCellRef().getFormKey();
            const auto integer = [&](std::uint8_t av) { return player ? service.getPlayerIntegerValue(av)
                : service.getNonPlayerIntegerValue(victim, av); };
            const auto base = [&](std::uint8_t av) { return player ? service.getPlayerBaseValue(av)
                : service.getNonPlayerBaseValue(key, av, world.getStore()); };
            const bool reactionOnly = disposition == ESM4::BlockContactDisposition::ReactionOnly;
            const bool generalHitBlock = reactionOnly
                && ESM4::combatMastery(base(ESM4::AV::HandToHand), ESM4::buildCombatMasterySettings(settings))
                    < ESM4::CombatMastery::Journeyman;
            // Counter-first selection and immediate Master disarm join the
            // World contact after this numeric preparation and armor-wear RNG.
            double itemCondition = 0;
            if (!item.isEmpty())
            {
                const auto& ref = item.getCellRef();
                itemCondition = ref.getNativeItemCondition() ? double(*ref.getNativeItemCondition())
                    : ref.getCharge() < 0 ? double(shield ? shield->mData.health : weapon->mData.health)
                    : double(ref.getCharge()) + ref.getChargeIntRemainder();
                if (!std::isfinite(itemCondition) || itemCondition < 0)
                    throw std::invalid_argument("invalid native blocking item condition");
                // A broken item can still block.
            }
            const float fatigue = player ? service.getPlayerValue(ESM4::AV::Fatigue) : service.getNonPlayerValue(victim, ESM4::AV::Fatigue);
            result.mAccepted = true;
            result.mUnarmed = item.isEmpty();
            if (shield)
                result.mSounds = ESM4::nativeNpcMeleeHitSounds({attackerWeaponType, -1,
                    (shield->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) ? 1 : 0, false, enchantedSound});
            else if (weapon)
            {
                result.mWeaponBlockSound = true;
                const auto layers = ESM4::nativeMeleeBlockSounds(attackerWeaponType,
                    static_cast<std::int32_t>(weapon->mData.type), enchantedSound);
                result.mSounds = std::array<std::string_view, 3>{layers[0], layers[1], {}};
            }
            else if (ESM4::combatMastery(base(ESM4::AV::Block), ESM4::buildCombatMasterySettings(settings))
                >= ESM4::CombatMastery::Journeyman)
            {
                result.mWeaponBlockSound = true;
                const auto layers = ESM4::nativeMeleeBlockSounds(-1, -1);
                result.mSounds = std::array<std::string_view, 3>{layers[0], layers[1], {}};
            }
            result.mFraction = reactionOnly ? 0.f : ESM4::blockFraction({integer(ESM4::AV::Block), integer(ESM4::AV::Luck),
                ESM4::combatFatigueRatio(fatigue, base(ESM4::AV::Fatigue)), equipment},
                ESM4::buildBlockSettings(settings), ESM4::buildPhysicalCombatSettings(settings));
            result.mRequestsAttackerRecoil = (reactionOnly && !generalHitBlock) || result.mFraction > 0;
            const auto costs = ESM4::blockContactCosts(base(ESM4::AV::Block), integer(ESM4::AV::Block), remaining,
                result.mFraction, !item.isEmpty(), ESM4::buildBlockCostSettings(settings),
                ESM4::buildCombatMasterySettings(settings));
            result.mDebit = costs.mFatigueDebit;
            result.mRemaining = ESM4::blockedHealthDamage(remaining, result.mFraction);
            if (costs.mBlockingItemWear > 0 && !(player && world.getGodModeState()))
            {
                const double current = itemCondition;
                std::optional<float> condition;
                if (shield)
                {
                    const bool heavy = shield->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor;
                    condition = ESM4::nativeArmorConditionAfterWear(current, costs.mBlockingItemWear,
                        base(heavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor), heavy ? ESM4::ArmorWeight::Heavy : ESM4::ArmorWeight::Light,
                        ESM4::buildArmorWearMasterySettings(settings), ESM4::buildCombatMasterySettings(settings));
                }
                else
                    condition = ESM4::nativeConditionAfterWear(current, costs.mBlockingItemWear);
                if (condition)
                {
                    auto change = captureOblivionPhysicalConditionChange(victim, item, *condition);
                    if (*condition == 0)
                    {
                        change.mBreakDisposition = shield ? shieldBreakDisposition(world, service, victim, *shield)
                            : weaponBreakDisposition(world, service, victim, *weapon);
                        if (change.mBreakDisposition == OblivionWeaponBreakDisposition::None)
                            return std::nullopt; // Undrawn broken-blocking-item state is not admitted here.
                        // Blocking wear may have changed the carried weapon.
                        if (shield)
                            result.mSounds.reset(); // Final material is selected after projected shield removal.
                        else
                        {
                            const auto layers = ESM4::nativeMeleeBlockSounds(attackerWeaponType, -1, enchantedSound);
                            result.mSounds = std::array<std::string_view, 3>{layers[0], layers[1], {}};
                        }
                    }
                    result.mConditions.push_back(std::move(change));
                }
            }
            return result;
        }

    }

    std::optional<OblivionUnarmedContactDamage> resolveOblivionUnarmedMeleeContact(
        MWBase::World& world, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        float normalizedDifficulty, bool sneaking, ESM4::MeleeStrikeKind kind)
    {
        if (!std::isfinite(normalizedDifficulty) || normalizedDifficulty < -1 || normalizedDifficulty > 1)
            throw std::invalid_argument("native unarmed contact difficulty outside normalized slider domain");
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service)
            return std::nullopt;
        const auto player = world.getPlayerPtr();
        const auto eligible = [&](const MWWorld::Ptr& ptr) {
            return !ptr.isEmpty() && (ptr == player || ptr.getType() == ESM::REC_NPC_4);
        };
        const bool creature = !attacker.isEmpty() && attacker.getType() == ESM::REC_CREA4;
        const bool creatureVictim = !victim.isEmpty() && victim.getType() == ESM::REC_CREA4;
        if ((!creature && !eligible(attacker)) || (!creatureVictim && !eligible(victim)))
            return std::nullopt;
        const auto integer = [&](const MWWorld::Ptr& ptr, std::uint8_t av) {
            return ptr == player ? service->getPlayerIntegerValue(av)
                : service->getNonPlayerIntegerValue(ptr, av);
        };
        const auto resistance = integer(victim, ESM4::AV::ResistNormalWeapons);
        if (kind > ESM4::MeleeStrikeKind::StandingPower
            && kind != ESM4::MeleeStrikeKind::LeftPower && kind != ESM4::MeleeStrikeKind::RightPower
            && kind != ESM4::MeleeStrikeKind::ForwardPower && kind != ESM4::MeleeStrikeKind::BackwardPower)
            return std::nullopt;
        auto incoming = creature ? oblivionCreatureNaturalContactDamage(world, attacker)
            : oblivionHandToHandContactDamage(world, attacker, victim);
        if (creatureHasUnresolvedContactSpells(*nativeWorld, *service, attacker)
            || creatureHasUnresolvedContactSpells(*nativeWorld, *service, victim))
            return std::nullopt; // Creature passive/contact effects must join this transaction.
        if (creature && !creatureUsesDefaultWeaponHitSound(world.getStore(), attacker))
            return std::nullopt;
        if (creature && incoming.mHealth < 0)
            return std::nullopt; // Signed negative source damage remains outside the admitted sink domain.
        // Zero natural damage still owns a real contact, attack expenditure,
        // block/reaction and sound. The sink skips its zero Health/Fatigue writes.
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        if (resistance >= ESM4::FullPercent)
        {
            const auto hand = attacker == player ? service->getPlayerBaseValue(ESM4::AV::HandToHand)
                                                 : service->getNonPlayerBaseValue(attacker.getCellRef().getFormKey(),
                                                       ESM4::AV::HandToHand, world.getStore());
            if (ESM4::combatMastery(hand, ESM4::buildCombatMasterySettings(settings))
                < ESM4::CombatMastery::Journeyman)
            {
                OblivionUnarmedContactDamage immune{0, 0};
                immune.mImmune = true;
                return immune;
            }
        }
        const float multiplier = creature ? 1.f
            : contactPowerMultiplier(world, *service, attacker, ESM4::AV::HandToHand, kind, settings);
        // Health and Fatigue damage are scaled separately.
        const auto sneak = contactSneakAttack(*nativeWorld, *service, attacker, victim, sneaking, -1, settings);
        incoming.mHealth = static_cast<float>(double(incoming.mHealth) * multiplier * sneak.mMultiplier);
        incoming.mFatigue *= multiplier;
        const auto armor = ESM4::mitigateArmor(incoming.mHealth, oblivionArmorRating(world, victim),
            ESM4::buildArmorRatingSettings(settings).mSkillMaximum, sneak.mBypassArmor);
        const auto block = prepareOrdinaryBlock(world, *service, attacker, victim, armor.mHealthDamage,
            -1, settings, false, sneak.mBypassBlock);
        if (!block)
            return std::nullopt;
        const auto role = victim == player ? ESM4::PlayerDamageRole::Victim
            : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
        const auto damage = ESM4::physicalContactDamage({incoming.mHealth, incoming.mFatigue}, block->mRemaining,
            normalizedDifficulty, ESM4::buildDifficultyDamageMultiplier(settings), role);
        PreparedArmorWear wear{block->mConditions, {}};
        // Knocked targets take no hand Fatigue damage, so armor wear still applies.
        if (incoming.mFatigue <= 0)
        {
            auto prepared = prepareOrdinaryArmorWear(world, *service, attacker, victim, incoming.mHealth,
                armor.mAbsorbedFraction, settings, block->mConditions,
                block->mAccepted ? std::optional<float>{ESM4::blockedArmorWear(
                    ESM4::armorWear(incoming.mHealth, armor.mAbsorbedFraction, ESM4::buildDurabilitySettings(settings)),
                    block->mFraction, block->mUnarmed)} : std::nullopt);
            if (!prepared)
                return std::nullopt;
            wear = std::move(*prepared);
        }
        constexpr std::uint8_t unavailableSkill = std::numeric_limits<std::uint8_t>::max();
        return OblivionUnarmedContactDamage{damage.mHealth, damage.mFatigue, block->mDebit, block->mFraction,
            incoming.mHealth, std::move(wear.mConditions), wear.mRandom,
            block->mAccepted, block->mWeaponBlockSound, block->mSounds, wear.mHitArmorClass,
            block->mRequestsAttackerRecoil,
            // Creature attacks use their own damage calculation.
            {block->mRemaining, damage.mFatigue, incoming.mHealth, block->mFraction,
                creature ? unavailableSkill : static_cast<std::uint8_t>(ESM4::AV::HandToHand),
                block->mRemaining > 0 || incoming.mFatigue > 0, block->mActiveBlock, block->mBareHandBlock, false},
            false, sneak.mMultiplier};
    }

    std::optional<OblivionUnarmedContactDamage> resolveOblivionOrdinaryUnarmedContact(
        MWBase::World& world, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        float normalizedDifficulty, bool sneaking)
    {
        return resolveOblivionUnarmedMeleeContact(world, attacker, victim, normalizedDifficulty,
            sneaking, ESM4::MeleeStrikeKind::Left);
    }

    namespace
    {

        std::optional<PreparedArmorWear> prepareOrdinaryArmorWear(MWBase::World& world,
            OblivionCombatService& service, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim, float incoming,
            float absorbedFraction, std::span<const ESM4::GameSetting* const> settings,
            std::span<const OblivionPhysicalConditionChange> prior, std::optional<float> adjustedWear)
        {
            PreparedArmorWear result{{prior.begin(), prior.end()}, {}};
            // Creature targets skip NPC armor selection.
            if (victim.getType() == ESM::REC_CREA4)
                return result;
            if (absorbedFraction <= 0)
                return result;
            const float wear = adjustedWear.value_or(
                ESM4::armorWear(incoming, absorbedFraction, ESM4::buildDurabilitySettings(settings)));
            if (wear <= 0)
                return result;
            const bool player = victim == world.getPlayerPtr();
            const auto key = player ? ESM::FormKey::dynamic("player", 1) : victim.getCellRef().getFormKey();
            const auto* values = service.findActorValues(key);
            if (!values)
                throw std::invalid_argument("native armor wear requires actor-value authority");
            struct Candidate { const ESM4::Armor* mBase = nullptr; MWWorld::Ptr mItem; };
            std::array<Candidate, ESM4::ArmorWearCount> candidates{};
            auto& inventory = victim.getClass().getInventoryStore(victim);
            for (auto item = inventory.begin(); item != inventory.end(); ++item)
            {
                if (!inventory.isEquipped(*item) || item->getType() != ESM::REC_ARMO)
                    continue; // Clothing provides no armor.
                // Original selection runs after blocking wear has already
                // removed a broken shield. Inspect that projected inventory.
                if (std::any_of(prior.begin(), prior.end(), [&](const auto& change) {
                    return change.mItem == *item && change.mBreakDisposition != OblivionWeaponBreakDisposition::None;
                })) continue;
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item->getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                const auto* armor = form ? world.getStore().get<ESM4::Armor>().search(*form) : nullptr;
                if (!armor)
                    throw std::invalid_argument("native armor wear has no winning armor definition");
                for (unsigned slot = 0; slot < candidates.size(); ++slot)
                {
                    const auto flag = ESM4::ArmorWearFlags[slot];
                    if (!(armor->mArmorFlags & flag))
                        continue;
                    if (flag == ESM4::Armor::TES4_Shield)
                    {
                        const auto carried = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
                        if (values->mProcess != ESM4::ActorValueProcess::Active
                            || carried == inventory.end() || *carried != *item)
                            continue;
                    }
                    if (candidates[slot].mBase)
                        throw std::invalid_argument("overlapping native equipped armor wear slots");
                    candidates[slot] = {armor, *item};
                }
            }
            std::array<bool, ESM4::ArmorWearCount> available{};
            for (unsigned i = 0; i < available.size(); ++i)
                available[i] = candidates[i].mBase != nullptr;
            const auto selected = ESM4::selectArmorWear(service.combatRandomState(), available,
                ESM4::buildArmorWearSelectionSettings(settings));
            result.mRandom = service.prepareCombatRandom(selected.mDraws);
            if (result.mRandom->mNextState != selected.mNextState)
                throw std::logic_error("native armor selection random preparation mismatch");
            if (!selected.mSlot)
                return result; // All seven failed draws still belong to this contact.
            const auto& candidate = candidates[static_cast<unsigned>(*selected.mSlot)];
            result.mHitArmorClass = (candidate.mBase->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) ? 1 : 0;
            if (candidate.mBase->mArmorFlags & ESM4::Armor::TES4_Shield)
            {
                // Check the attacker after selecting the armor piece.
                if (!oblivionBlockingPosture(world, attacker))
                    return result;
                const auto block = attacker == world.getPlayerPtr()
                    ? service.getPlayerBaseValue(ESM4::AV::Block)
                    : service.getNonPlayerBaseValue(
                          attacker.getCellRef().getFormKey(), ESM4::AV::Block, world.getStore());
                if (ESM4::combatMastery(block, ESM4::buildCombatMasterySettings(settings))
                    >= ESM4::CombatMastery::Journeyman)
                    return result;
            }
            if (player && world.getGodModeState())
                return result; // Selection still consumes its random draws.
            const auto& ref = candidate.mItem.getCellRef();
            const auto priorCondition = std::find_if(result.mConditions.begin(), result.mConditions.end(),
                [&](const auto& change) { return change.mItem == candidate.mItem; });
            const double current = priorCondition != result.mConditions.end() ? double(priorCondition->mCondition)
                : ref.getNativeItemCondition() ? double(*ref.getNativeItemCondition())
                : ref.getCharge() < 0 ? double(candidate.mBase->mData.health)
                : double(ref.getCharge()) + ref.getChargeIntRemainder();
            const bool heavy = candidate.mBase->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor;
            const auto skill = player ? service.getPlayerBaseValue(heavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor)
                : service.getNonPlayerBaseValue(key, heavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor, world.getStore());
            const auto condition = ESM4::nativeArmorConditionAfterWear(current, wear, skill,
                heavy ? ESM4::ArmorWeight::Heavy : ESM4::ArmorWeight::Light,
                ESM4::buildArmorWearMasterySettings(settings), ESM4::buildCombatMasterySettings(settings));
            if (!condition)
                throw std::logic_error("admitted native armor wear did not prepare a condition");
            // A condition change invalidates the cached armor rating.
            auto change = priorCondition != result.mConditions.end() ? *priorCondition
                : captureOblivionPhysicalConditionChange(victim, candidate.mItem, *condition);
            change.mCondition = *condition;
            if (*condition == 0 && (candidate.mBase->mArmorFlags & ESM4::Armor::TES4_Shield))
                change.mBreakDisposition = shieldBreakDisposition(world, service, victim, *candidate.mBase);
            // Keep the initial condition when multiple wear updates affect the same item.
            if (priorCondition != result.mConditions.end())
                *priorCondition = std::move(change);
            else
                result.mConditions.push_back(std::move(change));
            return result;
        }
    }

    namespace
    {
        struct PreparedWeaponEnchantment
        {
            float mHealth = 0;
            float mMagicka = 0;
            std::optional<OblivionPhysicalEnchantmentChargeChange> mCharge;
            bool mActive = false;
            std::optional<OblivionMeleeEnchantmentEffects> mTimedEffects;
            std::optional<ESM::FormKey> mInstantWeaponEffect;
            std::optional<OblivionWeaponAbsorb> mWeaponAbsorb;
            std::optional<ESM4::SpellEffect> mEquipmentDamage;
        };

        std::optional<PreparedWeaponEnchantment> prepareWeaponEnchantment(MWBase::World& world,
            OblivionCombatService& service, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
            const MWWorld::Ptr& item, const ESM4::Weapon& weapon, float difficulty,
            std::span<const ESM4::GameSetting* const> settings, const MWWorld::OblivionScriptManager* scripts)
        {
            const auto& store = world.getStore();
            if (const auto* custom = MWWorld::itemEnchantment(store, item.getCellRef().getRefId()))
            {
                const auto charge = ESM4::weaponEnchantmentCharge(
                    item.getCellRef().getEnchantmentCharge(), custom->mData.mCharge, custom->mData.mCost);
                PreparedWeaponEnchantment result;
                if (charge.mAvailable)
                {
                    result.mCharge = captureOblivionPhysicalEnchantmentChargeChange(attacker, item, *charge.mAfter);
                    result.mActive = true;
                }
                return result;
            }
            if (weapon.mEnchantment.isZeroOrUnset()) return PreparedWeaponEnchantment{};
            const auto* enchantment = store.get<ESM4::Enchantment>().search(weapon.mEnchantment);
            if (!enchantment) return std::nullopt;
            const auto cost = MWWorld::oblivionWeaponEnchantmentCost(store, *enchantment, settings);
            if (!cost) return std::nullopt;
            const auto charge = ESM4::weaponEnchantmentCharge(item.getCellRef().getEnchantmentCharge(),
                weapon.mEnchantmentPoints, *cost);
            if (!charge.mAvailable) return PreparedWeaponEnchantment{};
            const auto player = world.getPlayerPtr();
            const auto value = [&](std::uint8_t av) {
                return victim == player ? service.getPlayerValue(av) : service.getNonPlayerValue(victim, av);
            };
            if (value(ESM4::AV::SpellAbsorbChance) != 0 || value(ESM4::AV::SpellReflectChance) != 0)
                return std::nullopt;
            PreparedWeaponEnchantment result;
            result.mCharge = captureOblivionPhysicalEnchantmentChargeChange(attacker, item, *charge.mAfter);
            result.mActive = true;
            if (attacker == player && ESM4::soulTrapStrike(enchantment->mEffects))
                return result;
            const auto role = victim == player ? ESM4::PlayerDamageRole::Victim
                : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
            const auto instantElementalDamage = [&](const ESM4::SpellEffect& effect) -> std::optional<float> {
                const auto resistance = MWWorld::SpellRules::elementalResistance(effect.mId);
                if (!resistance)
                    return std::nullopt;
                const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
                if (effect.mScriptEffect || effect.mRange != ESM4::SpellEffect::Touch || effect.mArea || effect.mDuration
                    || effect.mActorValue != ESM4::AV::Health || !setting || !setting->mData || setting->mData->mAssociatedData != ESM4::AV::Health
                    || setting->mData->mResistanceActorValue != *resistance)
                    return std::nullopt;
                const float magnitude = effect.mMagnitude
                    * ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), value(*resistance));
                return ESM4::difficultyDamage(magnitude, difficulty,
                    ESM4::buildDifficultyDamageMultiplier(settings), role);
            };
            const auto prepareAbsorb = [&](const ESM4::SpellEffect& effect, unsigned duration) {
                const std::uint8_t av = effect.mId == ESM::fourCC("ABHE") ? ESM4::AV::Health : ESM4::AV::Magicka;
                const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
                if (result.mWeaponAbsorb || effect.mScriptEffect || effect.mRange != ESM4::SpellEffect::Touch
                    || effect.mArea || effect.mDuration != duration || effect.mActorValue != av || !setting
                    || !setting->mData || setting->mData->mAssociatedData != av
                    || setting->mData->mResistanceActorValue != ESM4::AV::ResistMagic)
                    return false;
                float amount = effect.mMagnitude * ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                if (av == ESM4::AV::Health)
                    amount = ESM4::difficultyDamage(amount, difficulty, ESM4::buildDifficultyDamageMultiplier(settings), role);
                amount = std::clamp(amount, 0.f, std::max(0.f, value(av)));
                result.mWeaponAbsorb = OblivionWeaponAbsorb{av, amount};
                if (av == ESM4::AV::Health)
                    result.mHealth += amount;
                else
                    result.mMagicka = amount;
                return true;
            };
            const auto& weaponEffects = enchantment->mEffects;
            if (auto timed = ESM4::prepareTimedWeaponMagic(
                    weaponEffects, value(ESM4::AV::ResistMagic), value(ESM4::AV::ResistParalysis)))
            {
                if (!timed->empty())
                {
                    result.mTimedEffects = OblivionMeleeEnchantmentEffects{ enchantment->mFormKey };
                    result.mTimedEffects->mTimedMagic = std::move(*timed);
                }
                return result;
            }
            // The superior blades add a one-second absorb to the scripted elemental hit.
            // Dawnfang and Duskfang store the two nonscripted effects in opposite orders.
            if (weaponEffects.size() == 3 || (weaponEffects.size() == 2
                    && (weaponEffects[0].mId == ESM::fourCC("SEFF") || weaponEffects[1].mId == ESM::fourCC("SEFF"))))
            {
                const auto disintegrates = [](const auto& effect) {
                    return effect.mId == ESM::fourCC("DIAR") || effect.mId == ESM::fourCC("DIWE");
                };
                const bool equipmentStrike = weaponEffects.size() == 2
                    && std::ranges::any_of(weaponEffects, disintegrates);
                for (const auto& effect : weaponEffects)
                {
                    if (effect.mId == ESM::fourCC("SEFF"))
                    {
                        constexpr unsigned hostile = 1u;
                        if (result.mInstantWeaponEffect || !scripts || !effect.mScriptEffect || effect.mRange != ESM4::SpellEffect::Touch
                            || effect.mArea || effect.mDuration || effect.mMagnitude
                            || (!equipmentStrike && effect.mScriptEffect->mVisualEffect.value_or(0))
                            || (effect.mScriptEffect->mFlags.value_or(0) & ~hostile)
                            || !scripts->supportsInstantWeaponEffect(effect.mScriptEffect->mScript))
                            return std::nullopt;
                        result.mInstantWeaponEffect = effect.mScriptEffect->mScript;
                    }
                    else if (equipmentStrike && disintegrates(effect))
                    {
                        auto damage = effect;
                        damage.mDuration = 0;
                        if (effect.mRange != ESM4::SpellEffect::Touch || !ESM4::isInstantEquipmentDamage(damage))
                            return std::nullopt;
                        // Apply the full condition loss on contact. Equipment damage
                        // over time has no active-effect owner yet.
                        const double resistance
                            = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                        damage.mMagnitude = static_cast<std::uint32_t>(std::min(65535.0,
                            effect.mMagnitude * resistance * std::max(1u, effect.mDuration)));
                        result.mEquipmentDamage = std::move(damage);
                    }
                    else if (effect.mId == ESM::fourCC("ABHE") || effect.mId == ESM::fourCC("ABSP"))
                    {
                        if (!prepareAbsorb(effect, 1))
                            return std::nullopt;
                    }
                    else
                    {
                        const auto health = instantElementalDamage(effect);
                        if (!health)
                            return std::nullopt;
                        result.mHealth += *health;
                    }
                }
                if (!result.mInstantWeaponEffect || result.mWeaponAbsorb.has_value() != (weaponEffects.size() == 3))
                    return std::nullopt;
                return result;
            }
            if (weaponEffects.size() == 2)
            {
                const auto& first = weaponEffects[0];
                const auto& second = weaponEffects[1];
                const auto key = store.get<ESM4::Enchantment>().findFormKey(weapon.mEnchantment);
                if (!key)
                    return std::nullopt;
                if (const auto* light = ESM4::strikeLight(weaponEffects))
                {
                    const auto damage = instantElementalDamage(light == &first ? second : first);
                    if (!damage)
                        return std::nullopt;
                    result.mHealth = *damage;
                    result.mTimedEffects = OblivionMeleeEnchantmentEffects{ *key };
                    return result;
                }
                const auto validTimedTouch = [&](const auto& effect, int resistance) {
                    const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
                    return !effect.mScriptEffect && effect.mRange == ESM4::SpellEffect::Touch && effect.mArea == 0 && effect.mDuration
                        && setting && setting->mData && setting->mData->mResistanceActorValue == resistance;
                };
                const auto& silence = first.mId == ESM::fourCC("SLNC") ? first : second;
                const auto& other = first.mId == ESM::fourCC("SLNC") ? second : first;
                if (silence.mId == ESM::fourCC("SLNC") && other.mId == ESM::fourCC("ABHE"))
                {
                    if (silence.mActorValue != ESM4::AV::Silence || silence.mMagnitude != 0
                        || !validTimedTouch(silence, ESM4::AV::ResistMagic) || !prepareAbsorb(other, 0))
                        return std::nullopt;
                    const float factor = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                    if (factor > 0)
                    {
                        OblivionMeleeEnchantmentEffects effects{*key};
                        effects.mSilenceDuration = silence.mDuration * factor;
                        result.mTimedEffects = effects;
                    }
                    return result;
                }
                const auto& damage = first.mId == ESM::fourCC("DGHE") ? first : second;
                const auto& weakness = first.mId == ESM::fourCC("DGHE") ? second : first;
                if (damage.mId == ESM::fourCC("DGHE") && weakness.mId == ESM::fourCC("WKMA"))
                {
                    const auto* damageSetting = MWWorld::oblivionWeaponEffect(store, damage.mId);
                    const auto* weaknessSetting = MWWorld::oblivionWeaponEffect(store, weakness.mId);
                    if (damage.mScriptEffect || damage.mRange != ESM4::SpellEffect::Touch || damage.mArea || damage.mDuration
                        || damage.mActorValue != ESM4::AV::Health || !damageSetting || !damageSetting->mData
                        || damageSetting->mData->mAssociatedData != ESM4::AV::Health
                        || damageSetting->mData->mResistanceActorValue != ESM4::AV::ResistMagic
                        || weakness.mActorValue != ESM4::AV::ResistMagic || !validTimedTouch(weakness, ESM4::AV::ResistMagic)
                        || !weaknessSetting || !weaknessSetting->mData || weaknessSetting->mData->mAssociatedData != ESM4::AV::ResistMagic)
                        return std::nullopt;
                    // Both effects resolve against the target's existing resistance, before
                    // replacing this weapon's previous weakness contribution.
                    const float factor = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                    result.mHealth = ESM4::difficultyDamage(damage.mMagnitude * factor,
                        difficulty, ESM4::buildDifficultyDamageMultiplier(settings), role);
                    OblivionMeleeEnchantmentEffects effects{*key};
                    effects.mMagicWeakness = weakness.mMagnitude * factor;
                    effects.mMagicWeaknessDuration = static_cast<float>(weakness.mDuration);
                    if (effects.mMagicWeakness > 0)
                        result.mTimedEffects = effects;
                    return result;
                }
                const auto& fire = first.mId == ESM::fourCC("FIDG") ? first : second;
                const auto& secondary = first.mId == ESM::fourCC("FIDG") ? second : first;
                const bool turnsUndead = secondary.mId == ESM::fourCC("TURN");
                const bool damagesMagicka = secondary.mId == ESM::fourCC("DGSP");
                if (fire.mId == ESM::fourCC("FIDG") && (turnsUndead || damagesMagicka))
                {
                    if (fire.mActorValue != ESM4::AV::Health || !validTimedTouch(fire, ESM4::AV::ResistFire))
                        return std::nullopt;
                    OblivionMeleeEnchantmentEffects effects{*key};
                    const float fireFactor = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), value(ESM4::AV::ResistFire));
                    effects.mHealthDamageRate = ESM4::difficultyDamage(fire.mMagnitude * fireFactor, difficulty,
                        ESM4::buildDifficultyDamageMultiplier(settings), role);
                    effects.mHealthDamageDuration = static_cast<float>(fire.mDuration);
                    const float magicFactor = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                    if (turnsUndead)
                    {
                        if (!validTimedTouch(secondary, ESM4::AV::ResistMagic))
                            return std::nullopt;
                        // TES4 Creature DATA distinguishes undead (2) from Daedra (1).
                        if (victim.getType() == ESM::REC_CREA4
                            && victim.get<ESM4::Creature>()->mBase->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead)
                            && magicFactor > 0
                            && victim.getClass().getCreatureStats(victim).getLevel() <= secondary.mMagnitude * magicFactor)
                            effects.mTurnUndeadDuration = secondary.mDuration * magicFactor;
                    }
                    else
                    {
                        const auto* setting = MWWorld::oblivionWeaponEffect(store, secondary.mId);
                        if (secondary.mScriptEffect || secondary.mRange != ESM4::SpellEffect::Touch || secondary.mArea
                            || secondary.mDuration || secondary.mActorValue != ESM4::AV::Magicka || !setting || !setting->mData
                            || setting->mData->mAssociatedData != ESM4::AV::Magicka || setting->mData->mResistanceActorValue != ESM4::AV::ResistMagic)
                            return std::nullopt;
                        result.mMagicka = secondary.mMagnitude * magicFactor;
                    }
                    if (effects.mHealthDamageRate > 0 || effects.mTurnUndeadDuration > 0)
                        result.mTimedEffects = effects;
                    return result;
                }
                // Rugdumph's Sword applies a paired skill transfer and Silence on touch.
                if (other.mId != ESM::fourCC("ABSK") || other.mActorValue != ESM4::AV::Speechcraft
                    || !validTimedTouch(other, ESM4::AV::ResistMagic)
                    || silence.mId != ESM::fourCC("SLNC") || silence.mActorValue != ESM4::AV::Silence || silence.mMagnitude != 0
                    || !validTimedTouch(silence, ESM4::AV::ResistMagic))
                    return std::nullopt;
                const float factor = ESM4::nativeEffectResistanceMultiplier(value(ESM4::AV::ResistMagic), 0);
                if (factor > 0)
                    result.mTimedEffects = OblivionMeleeEnchantmentEffects{*key,
                        std::trunc(other.mMagnitude * factor), static_cast<float>(other.mDuration),
                        silence.mDuration * factor};
                return result;
            }
            if (enchantment->mEffects.size() != 1) return std::nullopt;
            const auto health = instantElementalDamage(enchantment->mEffects.front());
            if (!health) return std::nullopt;
            result.mHealth = *health;
            return result;
        }
    }

    static float weaponContactDamage(MWBase::World& world, const MWWorld::Ptr& attacker,
        const MWWorld::Ptr& item, ESM4::MeleeStrikeKind kind);

    std::optional<OblivionWeaponContactDamage> resolveOblivionWeaponMeleeContact(
        MWBase::World& world, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        const MWWorld::Ptr& item, float normalizedDifficulty, bool sneaking, ESM4::MeleeStrikeKind kind)
    {
        if (!std::isfinite(normalizedDifficulty) || normalizedDifficulty < -1 || normalizedDifficulty > 1)
            throw std::invalid_argument("native weapon contact difficulty outside normalized slider domain");
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const auto player = world.getPlayerPtr();
        const auto eligible = [&](const MWWorld::Ptr& ptr) {
            return !ptr.isEmpty() && (ptr == player || ptr.getType() == ESM::REC_NPC_4);
        };
        const bool creatureVictim = !victim.isEmpty() && victim.getType() == ESM::REC_CREA4;
        const bool creatureAttacker = !attacker.isEmpty() && attacker.getType() == ESM::REC_CREA4;
        if (!service || (!eligible(attacker) && !creatureAttacker) || (!eligible(victim) && !creatureVictim)
            || attacker == victim)
            return std::nullopt;
        // Validate authority before class queries can initialize shared caches.
        if (victim == player) (void)service->getPlayerValue(ESM4::AV::Health);
        else (void)service->getNonPlayerValue(victim, ESM4::AV::Health);
        const auto resistance = victim == player ? service->getPlayerIntegerValue(ESM4::AV::ResistNormalWeapons)
            : service->getNonPlayerIntegerValue(victim, ESM4::AV::ResistNormalWeapons);
        if (kind > ESM4::MeleeStrikeKind::StandingPower
            && kind != ESM4::MeleeStrikeKind::LeftPower && kind != ESM4::MeleeStrikeKind::RightPower
            && kind != ESM4::MeleeStrikeKind::ForwardPower && kind != ESM4::MeleeStrikeKind::BackwardPower)
            return std::nullopt;
        const float rawIncoming = weaponContactDamage(world, attacker, item, kind);
        if (creatureHasUnresolvedContactSpells(*nativeWorld, *service, attacker)
            || creatureHasUnresolvedContactSpells(*nativeWorld, *service, victim))
            return std::nullopt; // Do not omit Creature passive/contact-effect consequences.
        if (rawIncoming < 0)
            return std::nullopt; // Signed bonus/nonpositive sink policy needs its own branch.
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
        const auto* weapon = world.getStore().get<ESM4::Weapon>().search(*id.getIf<ESM::FormId>());
        const auto enchantment = prepareWeaponEnchantment(world, *service, attacker, victim, item,
            *weapon, normalizedDifficulty, settings, MWWorld::scriptHost(*nativeWorld));
        if (!enchantment) return std::nullopt;
        const auto resisted = ESM4::resistNormalWeapon(rawIncoming, resistance,
            (weapon->mData.flags & 1u) || !weapon->mEnchantment.isZeroOrUnset()
                || MWWorld::itemEnchantment(world.getStore(), item.getCellRef().getRefId()));
        if (resisted.mImmune)
        {
            OblivionWeaponContactDamage immune{};
            immune.mImmune = true;
            return immune;
        }
        const auto weaponType = static_cast<std::int32_t>(weapon->mData.type);
        const auto sneak = contactSneakAttack(*nativeWorld, *service, attacker, victim, sneaking, weaponType, settings);
        const float incoming = resisted.mHealthDamage * sneak.mMultiplier;
        const auto durability = ESM4::buildDurabilitySettings(settings);
        std::optional<float> condition;
        auto breakDisposition = OblivionWeaponBreakDisposition::None;
        if (!(attacker == player && world.getGodModeState()))
        {
            const auto& ref = item.getCellRef();
            const double current = ref.getNativeItemCondition() ? double(*ref.getNativeItemCondition())
                : ref.getCharge() < 0 ? double(weapon->mData.health)
                : double(ref.getCharge()) + ref.getChargeIntRemainder();
            condition = ESM4::nativeConditionAfterWear(current, ESM4::weaponWear(weapon->mData.damage, durability));
            if (condition && *condition == 0)
                breakDisposition = weaponBreakDisposition(world, *service, attacker, *weapon);
        }
        const auto armor = ESM4::mitigateArmor(incoming, oblivionArmorRating(world, victim),
            ESM4::buildArmorRatingSettings(settings).mSkillMaximum, sneak.mBypassArmor);
        const auto block = prepareOrdinaryBlock(world, *service, attacker, victim,
            armor.mHealthDamage, weaponType, settings, enchantment->mActive, sneak.mBypassBlock);
        if (!block)
            return std::nullopt;
        const auto role = victim == player ? ESM4::PlayerDamageRole::Victim
            : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
        const auto damage = ESM4::physicalContactDamage({incoming, 0}, block->mRemaining,
            normalizedDifficulty, ESM4::buildDifficultyDamageMultiplier(settings), role);
        auto wear = prepareOrdinaryArmorWear(world, *service, attacker, victim, incoming, armor.mAbsorbedFraction, settings,
            block->mConditions, block->mAccepted ? std::optional<float>{ESM4::blockedArmorWear(
                ESM4::armorWear(incoming, armor.mAbsorbedFraction, ESM4::buildDurabilitySettings(settings)),
                block->mFraction, block->mUnarmed)} : std::nullopt);
        if (!wear)
            return std::nullopt;
        auto result = OblivionWeaponContactDamage{damage.mHealth, condition, std::move(wear->mConditions), wear->mRandom,
            incoming, block->mDebit, block->mFraction, block->mAccepted, block->mWeaponBlockSound, block->mSounds,
            wear->mHitArmorClass, breakDisposition, block->mRequestsAttackerRecoil,
            {block->mRemaining, 0, incoming, block->mFraction,
                static_cast<std::uint8_t>(ESM4::WeaponType::meleeSkill(weapon->mData.type)),
                block->mRemaining > 0, block->mActiveBlock, block->mBareHandBlock, true}};
        result.mSneakMultiplier = sneak.mMultiplier;
        const auto& coating = item.getCellRef().getNativeWeaponPoison();
        if (!coating.isNull())
        {
            const auto* poison = world.getStore().get<ESM4::Potion>().search(coating);
            const auto* winner = world.getStore().getFormKeyIndex().winner(coating);
            const auto poisonDamage = poison ? ESM4::instantWeaponPoisonDamage(*poison) : std::nullopt;
            const auto* scripts = MWWorld::scriptHost(*nativeWorld);
            const bool scripted = attacker == player && poison && scripts && scripts->supportsScriptedWeaponPoison(*poison);
            const bool timed = attacker == player && !MWWorld::mixtureEffects(world.getStore(), coating, true).empty();
            const float resistancePoison = victim == player ? service->getPlayerValue(ESM4::AV::ResistPoison)
                : service->getNonPlayerValue(victim, ESM4::AV::ResistPoison);
            if ((!poisonDamage && !timed && !scripted)
                || (winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH)))
                return std::nullopt;
            if (!block->mAccepted || scripted)
            {
                result.mPoisonHealth = poisonDamage.value_or(0) * std::max(0.f, 1.f - resistancePoison * .01f);
                result.mPoisonUse = OblivionPhysicalPoisonUse{attacker, item, coating};
            }
        }
        result.mEnchantmentHealth = enchantment->mHealth;
        result.mEnchantmentMagicka = enchantment->mMagicka;
        result.mWeaponAbsorb = enchantment->mWeaponAbsorb;
        result.mEnchantmentChargeChange = enchantment->mCharge;
        result.mMeleeEnchantmentEffects = enchantment->mTimedEffects;
        result.mInstantWeaponEffect = enchantment->mInstantWeaponEffect;
        result.mEquipmentDamage = enchantment->mEquipmentDamage;
        result.mEnchantedSound = enchantment->mActive;
        return result;
    }

    std::optional<OblivionWeaponContactDamage> resolveOblivionArrowContact(
        MWBase::World& world, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        float launchDamage, bool ignoresResistance, float normalizedDifficulty, const ESM4::Weapon* chargedBow)
    {
        auto* native = dynamic_cast<MWWorld::World*>(&world);
        auto* service = native ? MWMechanics::combatService(*native) : nullptr;
        if (!service || !std::isfinite(launchDamage) || launchDamage < 0)
            throw std::invalid_argument("native arrow contact requires finite launch damage and authority");
        const auto player = world.getPlayerPtr();
        const auto resistance = victim == player ? service->getPlayerValue(ESM4::AV::ResistNormalWeapons) : service->getNonPlayerValue(victim, ESM4::AV::ResistNormalWeapons);
        const auto resisted = ESM4::resistNormalWeapon(launchDamage, resistance, ignoresResistance || chargedBow);
        OblivionWeaponContactDamage result{};
        if (resisted.mImmune) { result.mImmune = true; return result; }
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const bool sneaking = !attacker.isEmpty()
            && attacker.getClass().getCreatureStats(attacker).getStance(CreatureStats::Stance_Sneak);
        const auto sneak = contactSneakAttack(
            *native, *service, attacker, victim, sneaking, ESM4::WeaponType::Bow, settings);
        result.mSneakMultiplier = sneak.mMultiplier;
        const float incoming = resisted.mHealthDamage * sneak.mMultiplier;
        const auto armor = ESM4::mitigateArmor(incoming, oblivionArmorRating(world, victim),
            ESM4::buildArmorRatingSettings(settings).mSkillMaximum, sneak.mBypassArmor);
        const auto block = prepareOrdinaryBlock(world, *service, attacker, victim, armor.mHealthDamage,
            ESM4::WeaponType::Bow, settings, false, sneak.mBypassBlock);
        if (!block) return {};
        const auto role = victim == player ? ESM4::PlayerDamageRole::Victim
            : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
        if (chargedBow)
        {
            const auto effects = MWWorld::oblivionInstantBowEffects(world.getStore(), *chargedBow);
            if (!effects) return {};
            const float resistMagic = victim == player ? service->getPlayerValue(ESM4::AV::ResistMagic) : service->getNonPlayerValue(victim, ESM4::AV::ResistMagic);
            const float factor = ESM4::nativeEffectResistanceMultiplier(resistMagic, 0);
            result.mEnchantmentHealth = ESM4::difficultyDamage(effects->mHealthDamage * factor, normalizedDifficulty,
                ESM4::buildDifficultyDamageMultiplier(settings), role);
            result.mEnchantmentMagicka = effects->mMagickaDamage * factor;
        }
        const auto damage = ESM4::physicalContactDamage({incoming, 0}, block->mRemaining,
            normalizedDifficulty, ESM4::buildDifficultyDamageMultiplier(settings), role);
        auto wear = prepareOrdinaryArmorWear(world, *service, attacker, victim, incoming, armor.mAbsorbedFraction,
            settings, block->mConditions, block->mAccepted ? std::optional<float>{ESM4::blockedArmorWear(
                ESM4::armorWear(incoming, armor.mAbsorbedFraction, ESM4::buildDurabilitySettings(settings)),
                block->mFraction, block->mUnarmed)} : std::nullopt);
        if (!wear) return {};
        result.mHealth = damage.mHealth;
        result.mVictimConditionChanges = std::move(wear->mConditions);
        result.mRandomTransition = wear->mRandom;
        result.mPreArmorDamage = incoming;
        result.mBlockFatigueDebit = block->mDebit;
        result.mBlockAbsorbedFraction = block->mFraction;
        result.mBlockAccepted = block->mAccepted;
        result.mHitArmorClass = wear->mHitArmorClass;
        return result;
    }

    static float weaponContactDamage(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& item, ESM4::MeleeStrikeKind kind)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const auto player = world.getPlayerPtr();
        if (!service || attacker.isEmpty()
            || (attacker != player && attacker.getType() != ESM::REC_NPC_4 && attacker.getType() != ESM::REC_CREA4)
            || item.isEmpty() || item.getType() != ESM::REC_WEAP)
            throw std::invalid_argument("native ordinary weapon query requires a native actor and equipped weapon");
        // Reject absent or mismatched authority before the shared class can
        // lazily construct its inventory/custom-data cache.
        if (attacker == player)
            (void)service->getPlayerValue(ESM4::AV::Health);
        else
            (void)service->getNonPlayerValue(attacker, ESM4::AV::Health);
        auto& inventory = attacker.getClass().getInventoryStore(attacker);
        const auto carried = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        if (item.getContainerStore() != &inventory || carried == inventory.end() || *carried != item)
            throw std::invalid_argument("native ordinary weapon query requires the attacker's equipped instance");
        const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
        const auto* form = id.getIf<ESM::FormId>();
        const auto* weapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
        if (!weapon || !ESM4::WeaponType::melee(weapon->mData.type) || weapon->mData.health == 0)
            throw std::invalid_argument("native ordinary weapon query requires a finite-domain melee definition");
        const auto current = [&](std::uint8_t av) { return attacker == player ? service->getPlayerValue(av)
            : service->getNonPlayerValue(attacker, av); };
        const auto integer = [&](std::uint8_t av) {
            const double value = std::trunc(double(current(av)));
            if (!std::isfinite(value) || value < std::numeric_limits<std::int32_t>::min()
                || value > std::numeric_limits<std::int32_t>::max())
                throw std::invalid_argument("native weapon float AV conversion exceeds int32 domain");
            return static_cast<std::int32_t>(value);
        };
        // Original item reader returns double. Missing condition means the
        // unsigned original maximum, before division and the float ratio store.
        const auto& ref = item.getCellRef();
        const double condition = ref.getNativeItemCondition() ? double(*ref.getNativeItemCondition())
            : ref.getCharge() < 0 ? double(weapon->mData.health)
            : double(ref.getCharge()) + ref.getChargeIntRemainder();
        if (!std::isfinite(condition) || condition < 0)
            throw std::invalid_argument("invalid native weapon condition");
        const float ratio = static_cast<float>(condition / weapon->mData.health);
        const auto key = attacker == player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        const auto baseFatigue = attacker == player ? service->getPlayerBaseValue(ESM4::AV::Fatigue)
            : service->getNonPlayerBaseValue(key, ESM4::AV::Fatigue, world.getStore());
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const float damage = ESM4::weaponDamage(
            { integer(ESM4::WeaponType::meleeSkill(weapon->mData.type)), integer(ESM4::AV::Luck), integer(0),
                weapon->mData.damage, ratio, ESM4::combatFatigueRatio(current(ESM4::AV::Fatigue), baseFatigue),
                // Creature attacks skip the power multiplier.
                attacker.getType() == ESM::REC_CREA4
                    ? 1.f
                    : contactPowerMultiplier(world, *service, attacker,
                          ESM4::WeaponType::meleeSkill(weapon->mData.type), kind, settings) },
            ESM4::buildPhysicalCombatSettings(settings));
        const auto bonus = attacker == player ? service->getPlayerIntegerValue(ESM4::AV::AttackBonus)
            : service->getNonPlayerIntegerValue(attacker, ESM4::AV::AttackBonus);
        const float total = ESM4::addWeaponAttackBonus(damage, bonus);
        if (!std::isfinite(total))
            throw std::invalid_argument("nonfinite native weapon damage");
        return total;
    }

    std::optional<OblivionWeaponContactDamage> resolveOblivionOrdinaryWeaponContact(
        MWBase::World& world, const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        const MWWorld::Ptr& item, float normalizedDifficulty, bool sneaking)
    {
        return resolveOblivionWeaponMeleeContact(world, attacker, victim, item,
            normalizedDifficulty, sneaking, ESM4::MeleeStrikeKind::Left);
    }

    float oblivionOrdinaryWeaponContactDamage(MWBase::World& world,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& item)
    {
        return weaponContactDamage(world, attacker, item, ESM4::MeleeStrikeKind::Left);
    }
}
