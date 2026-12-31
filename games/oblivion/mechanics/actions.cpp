#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/enchanting.hpp>
#include <components/esm3/loadench.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/rules/actiontiming.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/rules/ingredientuse.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/rules/projectilerules.hpp>
#include "combatprojection.hpp"
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <components/esm4/loadspel.hpp>

#include <components/esm4/loadlvsp.hpp>

#include <games/oblivion/rules/masteryrules.hpp>
#include <games/oblivion/mechanics/oblivionranged.hpp>
#include "oblivionmelee.hpp"
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionspawn.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivionspelloverrides.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadidle.hpp>

#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <games/oblivion/rules/fatigueexpenditure.hpp>
#include <games/oblivion/rules/nativeclampsequence.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <optional>
#include <list>
#include <limits>
#include <set>

#include <games/oblivion/classes/esm4interactive.hpp>

#include <games/oblivion/rules/physicalcombat.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadachr.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/strikeeffects.hpp>

namespace MWMechanics
{
    using namespace CombatDetail;

    void CombatDetail::applyTimedEnchantmentModifier(
        ESM4::RuntimeActorValues& values, ESM4::RuntimeMeleeEnchantmentModifier incoming)
    {
        incoming.validate();
        auto& effects = values.mMeleeEnchantmentModifiers;
        const auto current = std::find_if(effects.begin(), effects.end(), [&](const auto& effect) {
            return effect.mEnchantment == incoming.mEnchantment && effect.mOtherActor == incoming.mOtherActor
                && effect.mActorValue == incoming.mActorValue;
        });
        if (current == effects.end())
        {
            changeMeleeEnchantmentModifier(values, incoming.mActorValue, incoming.mDelta);
            effects.push_back(std::move(incoming));
        }
        else
        {
            changeMeleeEnchantmentModifier(values, incoming.mActorValue, incoming.mDelta - current->mDelta);
            *current = std::move(incoming);
        }
    }

    const ESM4::RuntimeBowState* OblivionCombatService::findBowState(const ESM::FormKey& actor) const
    {
        const auto found = mBowStates.find(actor);
        return found == mBowStates.end() ? nullptr : &found->second;
    }

    std::uint64_t OblivionCombatService::beginBowDraw(const ESM::FormKey& actor,
        ESM4::RuntimeBowState prepared)
    {
        prepared.mActionId = 1;
        prepared.mAction = ESM4::ProcessAction::DrawBow;
        prepared.mReleaseCommitted = false;
        prepared.mProgress.mPhase = ESM4::BowAnimationPhase::Start;
        prepared.validate();
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        const auto* melee = findMeleeState(actor);
        if (!values || !life || values->mBase != life->mBase || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Upright
            || values->mProcessAction != ESM4::ProcessAction::Idle || mBowStates.contains(actor)
            || mSpellCasts.contains(actor)
            || (melee
                && (melee->mStrike || melee->mReaction
                    || (melee->mFirstPerson && (melee->mFirstPerson->mReaction || melee->mFirstPerson->mStrike))))
            || getProcessParalysis(actor) != 0)
            throw std::invalid_argument("native bow draw requires an idle, awake Active actor");
        prepared.mPlayerHoldLatched = values->mOwner == ESM4::ActorValueOwner::Player;
        // Prepare map nodes and owned strings before allocating an action ID.
        decltype(mBowStates) states;
        states.emplace(actor, std::move(prepared));
        auto stateNode = states.extract(states.begin());
        decltype(mAnimationClocks) clocks;
        clocks.emplace(actor, 0);
        auto clockNode = clocks.extract(clocks.begin());
        const auto id = allocateAction(actor);
        stateNode.mapped().mActionId = id;
        mBowStates.insert(std::move(stateNode));
        if (!mAnimationClocks.contains(actor)) mAnimationClocks.insert(std::move(clockNode));
        mActorValues.find(actor)->second.mProcessAction = ESM4::ProcessAction::DrawBow;
        if (values->mOwner == ESM4::ActorValueOwner::Player) mPlayerBowTimer = 0;
        return id;
    }

    bool OblivionCombatService::bindBowPlayback(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto* bow = findBowState(actor);
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!bow || bow->mActionId != id || !values || !life
            || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Upright
            || (values->mProcessAction != ESM4::ProcessAction::Idle && values->mProcessAction != bow->mAction)
            || getProcessParalysis(actor) != 0)
            return false;
        mActorValues.find(actor)->second.mProcessAction = bow->mAction;
        return true;
    }

    ESM4::BowActionEvent OblivionCombatService::pendingBowEvent(const ESM::FormKey& actor,
        bool present, bool running) const
    {
        const auto* bow = findBowState(actor);
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!bow || bow->mReleaseCommitted || !isActionPending(bow->mActionId, actor)
            || !values || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Upright || values->mProcessAction != bow->mAction
            || getProcessParalysis(actor) != 0)
            return ESM4::BowActionEvent::None;
        return ESM4::bowActionEvent(bow->mAction, bow->mProgress.mPhase, present, running);
    }

    bool OblivionCombatService::advancePlayerBowPlayback(std::uint64_t id, const ESM::FormKey& actor,
        float duration, bool held, bool pressed, bool ready, bool blocked, bool running)
    {
        const auto* values = findActorValues(actor);
        const auto found = mBowStates.find(actor);
        if (!values || values->mOwner != ESM4::ActorValueOwner::Player
            || found == mBowStates.end() || found->second.mActionId != id)
            return false;
        const auto result = ESM4::playerBowHold({ held, pressed, ready, false, blocked,
            ESM4::AnimationCategory::AttackBow, 0, found->second.mProgress.mPhase, found->second.mPlayerHoldLatched });
        const auto timer = ESM4::playerBowTimerAfterInput(playerBowTimer(), duration,
            found->second.mAction, found->second.mProgress.mPhase, held, pressed, ready, blocked);
        if (!advanceBowPlaybackImpl(id, actor, duration, result.mPaused, running, false))
            return false;
        mPlayerBowTimer = timer;
        found->second.mPlayerHoldLatched = result.mLatched;
        return true;
    }

    bool OblivionCombatService::advanceBowPlayback(std::uint64_t id, const ESM::FormKey& actor,
        float duration, bool paused, bool running)
    {
        return advanceBowPlaybackImpl(id, actor, duration, paused, running, true);
    }

    bool OblivionCombatService::advanceBowPlaybackImpl(std::uint64_t id, const ESM::FormKey& actor,
        float duration, bool paused, bool running, bool updatePlayerTimer)
    {
        const auto found = mBowStates.find(actor);
        if (found == mBowStates.end() || found->second.mActionId != id || !running)
            return false;
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        auto& bow = found->second;
        if (!values || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Upright || values->mProcessAction != bow.mAction
            || getProcessParalysis(actor) != 0
            || pendingBowEvent(actor, true, true) != ESM4::BowActionEvent::None
            || bow.mProgress.mPhase == ESM4::BowAnimationPhase::End)
            return false;
        const auto clock = mAnimationClocks.find(actor);
        if (clock == mAnimationClocks.end())
            throw std::invalid_argument("native bow frame requires its owned clock");
        const auto nextClock = ESM4::advanceMeleeAnimationClock(clock->second, duration);
        auto candidate = bow;
        candidate.mProgress = ESM4::advanceBowPlayback(bow.mProgress, nextClock, duration,
            bow.mKeyTimes.front(), bow.mKeyTimes, paused, bow.mPlaybackRate);
        candidate.validate();
        const auto melee = mMeleeStates.find(actor);
        std::optional<float> firstClock;
        if (melee != mMeleeStates.end() && melee->second.mFirstPerson)
            firstClock = ESM4::advanceMeleeAnimationClock(melee->second.mFirstPerson->mClock, duration);
        std::optional<float> timer;
        if (updatePlayerTimer && values->mOwner == ESM4::ActorValueOwner::Player)
            timer = ESM4::advancePlayerBowTimer(playerBowTimer(), duration, bow.mAction, bow.mProgress.mPhase);
        // No allocations or callbacks after preparing every selected result.
        clock->second = nextClock;
        if (firstClock) melee->second.mFirstPerson->mClock = *firstClock;
        bow.mProgress = candidate.mProgress;
        if (timer) mPlayerBowTimer = *timer;
        return true;
    }

    bool OblivionCombatService::confirmBowAttachment(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto found = mBowStates.find(actor);
        if (found == mBowStates.end() || found->second.mActionId != id
            || pendingBowEvent(actor, true, true) != ESM4::BowActionEvent::Attach)
            return false;
        found->second.mAction = ESM4::ProcessAction::ArrowAttached;
        mActorValues.find(actor)->second.mProcessAction = ESM4::ProcessAction::ArrowAttached;
        return true;
    }

    bool OblivionCombatService::commitBowRelease(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto found = mBowStates.find(actor);
        if (found == mBowStates.end() || found->second.mActionId != id
            || pendingBowEvent(actor, true, true) != ESM4::BowActionEvent::Release)
            return false;
        mActions.consume(id);
        mActionOwners.erase(id);
        found->second.mReleaseCommitted = true;
        found->second.mAction = ESM4::ProcessAction::AttackRelease;
        mActorValues.find(actor)->second.mProcessAction = ESM4::ProcessAction::AttackRelease;
        return true;
    }

    struct OblivionCombatService::PreparedBowRelease::Impl
    {
        OblivionCombatService* mOwner = nullptr;
        std::shared_ptr<const char> mIdentity;
        MWWorld::InventoryStore* mInventory = nullptr;
        MWBase::World* mWorld = nullptr;
        bool mGodMode = false;
        MWWorld::Ptr mBow, mActor;
        DrawState mExpectedDrawState = DrawState::Nothing;
        std::unique_ptr<MWWorld::InventoryStore::PreparedUnequip> mBreakUnequip;
        std::unique_ptr<MWWorld::InventoryStore::PreparedAmmunitionDebit> mAmmunition;
        MWWorld::OblivionArrowLaunch mLaunch;
        ESM4::RuntimeActorValues mExpectedValues, mValues;
        ESM4::RuntimeActorLife mLife;
        ESM4::RuntimeBowState mState;
        std::optional<ESM4::RuntimeActorBaseOverride> mBase;
        std::optional<float> mTimer;
        float mClock = 0;
        std::optional<float> mExpectedCondition;
        std::optional<float> mExpectedExtraScale;
        int mExpectedCharge = -1;
        float mExpectedRemainder = 0;
        std::uint32_t mExpectedEnchantmentCharge = 0;
        std::optional<float> mEnchantmentChargeAfter;
        ESM::RefId mExpectedOwner, mExpectedFaction;
        std::string mExpectedGlobal;
        int mExpectedFactionRank = 0;
        std::optional<std::int32_t> mExpectedNativeOwnershipRank;
        ESM::RefId mExpectedNativeOwnershipGlobal;
        std::unique_ptr<MWWorld::CellRef> mCondition;
        std::unique_ptr<OblivionActorProjection> mPlayerView;
        std::unique_ptr<PreparedNonPlayerView> mNpcView;
        bool mDebitAmmunition = false;
        bool mCommitted = false;
        bool mNotified = false;
    };

    OblivionCombatService::PreparedBowRelease::PreparedBowRelease(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedBowRelease::~PreparedBowRelease() = default;
    OblivionCombatService::PreparedBowRelease::PreparedBowRelease(PreparedBowRelease&&) noexcept = default;
    OblivionCombatService::PreparedBowRelease&
    OblivionCombatService::PreparedBowRelease::operator=(PreparedBowRelease&&) noexcept = default;

    const MWWorld::OblivionArrowLaunch& OblivionCombatService::PreparedBowRelease::launch() const
    {
        if (!mImpl) throw std::invalid_argument("moved-from native bow release");
        return mImpl->mLaunch;
    }

    std::unique_ptr<OblivionCombatService::PreparedBowRelease>
    OblivionCombatService::prepareBowRelease(
        MWBase::World& world, const MWWorld::Ptr& actor, std::uint64_t id)
    {
        auto* native = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        if (!native || MWMechanics::combatService(*native) != this || actor.isEmpty())
            throw std::invalid_argument("native bow release requires its actual world authority");
        const bool player = actor == world.getPlayerPtr();
        const auto& values = player ? playerValues() : nonPlayerValues(actor);
        const auto key = values.mActor;
        const auto* state = findBowState(key);
        const auto* life = findActorLife(key);
        if (!state || state->mActionId != id || !life
            || pendingBowEvent(key, true, true) != ESM4::BowActionEvent::Release)
            throw std::invalid_argument("native bow release requires an admitted pending Release");
        // Sample launch before shot fatigue or condition changes.
        auto launch = sampleOblivionEquippedArrowLaunch(world, actor, playerBowTimer());
        if (launch.mBow != state->mBowBase || launch.mAmmunition != state->mAmmoBase)
            throw std::invalid_argument("native bow release equipped forms differ from the owned draw");
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto bow = *inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto& store = world.getStore();
        const auto idValue = MWWorld::OblivionProfileServices::nativeItemId(store, bow.getCellRef().getRefId());
        const auto* definition = store.get<ESM4::Weapon>().search(idValue);
        const auto& reference = bow.getCellRef();
        if (const auto& poison = reference.getNativeWeaponPoison(); !poison.isNull())
        {
            const auto* potion = store.search<ESM4::Potion>(poison);
            const auto* scripts = MWWorld::scriptHost(*native);
            if (!player || ((!potion || !scripts || !scripts->supportsScriptedWeaponPoison(*potion))
                               && MWWorld::mixtureEffects(store, poison, true).empty()))
                throw std::invalid_argument("unsupported native bow poison");
            launch.mPoison = poison;
        }
        const double condition = reference.getNativeItemCondition() ? double(*reference.getNativeItemCondition())
            : reference.getCharge() < 0 ? double(definition->mData.health)
            : double(reference.getCharge()) + reference.getChargeIntRemainder();
        if (reference.getCount() != 1 || !(condition > 0))
            throw std::invalid_argument("native bow release requires one unbroken equipped bow");
        const bool godMode = player && world.getGodModeState();
        auto prepared = std::make_unique<PreparedBowRelease::Impl>();
        // This also guards borrowed bow pointers for NPC/god-mode releases;
        // those callers never commit its count mutation.
        prepared->mAmmunition = inventory.prepareAmmunitionDebit();
        prepared->mInventory = &inventory;
        prepared->mWorld = &world;
        prepared->mGodMode = world.getGodModeState();
        prepared->mBow = bow;
        prepared->mActor = actor;
        prepared->mExpectedDrawState = actor.getClass().getCreatureStats(actor).getDrawState();
        if (prepared->mExpectedDrawState != DrawState::Nothing
            && prepared->mExpectedDrawState != DrawState::Weapon
            && prepared->mExpectedDrawState != DrawState::Spell)
            throw std::invalid_argument("invalid native bow release draw state");
        prepared->mLaunch = std::move(launch);
        prepared->mExpectedValues = values;
        prepared->mValues = values;
        prepared->mLife = *life;
        prepared->mState = *state;
        if (const auto* base = findActorBase(values.mBase)) prepared->mBase = *base;
        prepared->mTimer = mPlayerBowTimer;
        prepared->mClock = animationClock(key);
        prepared->mExpectedCondition = reference.getNativeItemCondition();
        prepared->mExpectedExtraScale = reference.getNativeItemScale();
        if (prepared->mExpectedExtraScale && !std::isfinite(*prepared->mExpectedExtraScale))
            throw std::invalid_argument("Invalid native bow ExtraScale");
        prepared->mExpectedCharge = reference.getCharge();
        prepared->mExpectedRemainder = reference.getChargeIntRemainder();
        prepared->mExpectedEnchantmentCharge = std::bit_cast<std::uint32_t>(reference.getEnchantmentCharge());
        prepared->mExpectedOwner = reference.getOwner();
        prepared->mExpectedFaction = reference.getFaction();
        prepared->mExpectedGlobal = reference.getGlobalVariable();
        prepared->mExpectedFactionRank = reference.getFactionRank();
        prepared->mExpectedNativeOwnershipRank = reference.getNativeOwnershipRank();
        prepared->mExpectedNativeOwnershipGlobal = reference.getNativeOwnershipGlobal();
        prepared->mDebitAmmunition = player && !godMode;
        std::vector<const ESM4::GameSetting*> settings;
        if (!godMode || !definition->mEnchantment.isZeroOrUnset())
        {
            std::set<ESM::FormId> seen;
            for (const auto& setting : store.get<ESM4::GameSetting>())
                if (seen.insert(setting.mId).second)
                    settings.push_back(store.get<ESM4::GameSetting>().search(setting.mId));
        }
        if (const auto* custom = MWWorld::itemEnchantment(store, reference.getRefId()))
        {
            const auto charge = ESM4::weaponEnchantmentCharge(
                reference.getEnchantmentCharge(), custom->mData.mCharge, custom->mData.mCost);
            if (charge.mAvailable)
            {
                // Carry the enchanted instance's record through flight. The
                // player can change equipment between release and contact.
                prepared->mLaunch.mBow = *MWWorld::OblivionInventory::sharedKey(reference.getRefId());
                prepared->mLaunch.mEnchanted = true;
                if (!godMode)
                    prepared->mEnchantmentChargeAfter = charge.mAfter;
            }
        }
        else if (!definition->mEnchantment.isZeroOrUnset())
        {
            const auto* enchantment = store.get<ESM4::Enchantment>().search(definition->mEnchantment);
            if (!enchantment || !MWWorld::oblivionInstantBowEffects(store, *definition))
                throw std::invalid_argument("unsupported native bow enchantment");
            const auto cost = MWWorld::oblivionWeaponEnchantmentCost(store, *enchantment, settings);
            if (!cost) throw std::invalid_argument("unsupported native bow enchantment cost");
            const auto charge = ESM4::weaponEnchantmentCharge(reference.getEnchantmentCharge(),
                definition->mEnchantmentPoints, *cost);
            prepared->mLaunch.mEnchanted = charge.mAvailable;
            if (!godMode) prepared->mEnchantmentChargeAfter = charge.mAfter;
        }
        if (!godMode)
        {
            const auto wear = ESM4::weaponWear(definition->mData.damage, ESM4::buildDurabilitySettings(settings));
            if (const auto after = ESM4::nativeConditionAfterWear(condition, wear))
            {
                if (*after == 0 && prepared->mExpectedDrawState == DrawState::Weapon)
                {
                    // Original admitted break dispatch keeps Player/quest
                    // weapons in inventory and unequips them. Other NPC bows
                    // require an independently prepared dropped reference.
                    if (!player && !(definition->mFlags & ESM4::Rec_Persistent))
                        throw std::invalid_argument("native NPC bow break drop is not prepared");
                    prepared->mBreakUnequip = inventory.prepareUnequip(MWWorld::InventoryStore::Slot_CarriedRight);
                }
                prepared->mCondition = std::make_unique<MWWorld::CellRef>(reference);
                prepared->mCondition->setNativeItemCondition(*after);
            }
            const float current
                = player ? getPlayerValue(ESM4::AV::Fatigue) : getNonPlayerValue(actor, ESM4::AV::Fatigue);
            const float debit = canSpendFatigue(actor) && current > 0
                ? std::min(current, prepared->mLaunch.mShotFatigueDebit) : 0;
            if (debit > 0)
                prepared->mValues.mValues[ESM4::AV::Fatigue]
                    = ESM4::changeActorValueModifier(prepared->mValues.mValues[ESM4::AV::Fatigue], values.mOwner,
                        ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, -debit);
        }
        prepared->mValues.mProcessAction = ESM4::ProcessAction::AttackRelease;
        if (player)
        {
            preparePlayerValues(prepared->mValues, MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
            prepared->mPlayerView = std::make_unique<OblivionActorProjection>(
                actor.getClass().getNpcStats(actor),
                actorProjection(prepared->mValues, nullptr, life, mPlayerApparelModifiers));
        }
        else
            prepared->mNpcView = std::make_unique<PreparedNonPlayerView>(
                actor, prepared->mValues, findActorBase(values.mBase), life);
        prepared->mValues.validate();
        if (!mPreparedReleaseIdentity.mValue)
            mPreparedReleaseIdentity.mValue = std::make_shared<const char>();
        prepared->mOwner = this;
        prepared->mIdentity = mPreparedReleaseIdentity.mValue;
        return std::unique_ptr<PreparedBowRelease>(new PreparedBowRelease(std::move(prepared)));
    }

    bool OblivionCombatService::validateBowRelease(
        const PreparedBowRelease& release, const MWWorld::InventoryStore& inventory) const noexcept
    {
        const auto* prepared = release.mImpl.get();
        if (!prepared || prepared->mOwner != this
            || prepared->mIdentity != mPreparedReleaseIdentity.mValue || prepared->mCommitted
            || prepared->mInventory != &inventory
            || !inventory.validatePreparedAmmunitionDebit(*prepared->mAmmunition)
            || prepared->mWorld->getGodModeState() != prepared->mGodMode)
            return false;
        const auto& key = prepared->mExpectedValues.mActor;
        const auto* values = findActorValues(key);
        const auto* life = findActorLife(key);
        const auto* state = findBowState(key);
        const auto* base = findActorBase(prepared->mExpectedValues.mBase);
        const auto clock = mAnimationClocks.find(key);
        if (!values || *values != prepared->mExpectedValues || !life || *life != prepared->mLife
            || !state || *state != prepared->mState || !isActionPending(state->mActionId, key)
            || clock == mAnimationClocks.end() || clock->second != prepared->mClock
            || mPlayerBowTimer != prepared->mTimer
            || bool(base) != prepared->mBase.has_value()
            || (base && *base != *prepared->mBase))
            return false;
        if ((prepared->mBreakUnequip && !inventory.validatePreparedUnequip(*prepared->mBreakUnequip))
            || prepared->mActor.getClass().getCreatureStats(prepared->mActor).getDrawState()
                != prepared->mExpectedDrawState)
            return false;
        const auto slot = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        if (slot == inventory.end() || *slot != prepared->mBow) return false;
        const auto& ref = prepared->mBow.getCellRef();
        return ref.supportsNativeItemCondition()
            && (!prepared->mCondition || prepared->mCondition->supportsNativeItemCondition())
            && ref.getCount() == 1 && ref.getNativeItemCondition() == prepared->mExpectedCondition
            && ref.hasNativeItemScale(prepared->mExpectedExtraScale)
            && ref.getCharge() == prepared->mExpectedCharge
            && ref.getChargeIntRemainder() == prepared->mExpectedRemainder
            && std::bit_cast<std::uint32_t>(ref.getEnchantmentCharge()) == prepared->mExpectedEnchantmentCharge
            && ref.getNativeWeaponPoison() == prepared->mLaunch.mPoison
            && ref.getOwner() == prepared->mExpectedOwner
            && ref.getFaction() == prepared->mExpectedFaction
            && ref.getGlobalVariable() == prepared->mExpectedGlobal
            && ref.getFactionRank() == prepared->mExpectedFactionRank
            && ref.getNativeOwnershipRank() == prepared->mExpectedNativeOwnershipRank
            && ref.getNativeOwnershipGlobal() == prepared->mExpectedNativeOwnershipGlobal;
    }

    bool OblivionCombatService::commitBowRelease(
        PreparedBowRelease& release, MWWorld::InventoryStore& inventory) noexcept
    {
        if (!validateBowRelease(release, inventory)) return false;
        auto& prepared = *release.mImpl;
        if (prepared.mDebitAmmunition && !inventory.commitPreparedAmmunitionDebit(*prepared.mAmmunition))
            return false;
        static_assert(std::is_nothrow_swappable_v<MWWorld::CellRef>);
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorValues>);
        // The storage variants were checked before the ammunition write.
        // Publish only final wear, preserving every unrelated instance field.
        if (prepared.mCondition)
            (void)prepared.mBow.getCellRef().swapNativeItemCondition(*prepared.mCondition);
        // All exact slot/count/lifetime checks precede the first resource
        // write. Ammunition debit and condition swap preserve the bow count
        // and its slot, so this already-validated commit cannot become stale.
        if (prepared.mEnchantmentChargeAfter)
            prepared.mBow.getCellRef().setEnchantmentCharge(*prepared.mEnchantmentChargeAfter);
        if (!prepared.mLaunch.mPoison.isNull())
        {
            ESM::FormKey empty;
            prepared.mBow.getCellRef().swapNativeWeaponPoison(empty);
        }
        if (prepared.mBreakUnequip)
            (void)inventory.commitPreparedUnequip(*prepared.mBreakUnequip);
        const auto& key = prepared.mExpectedValues.mActor;
        std::swap(mActorValues.find(key)->second, prepared.mValues);
        mActions.consume(prepared.mState.mActionId);
        mActionOwners.erase(prepared.mState.mActionId);
        auto& state = mBowStates.find(key)->second;
        state.mReleaseCommitted = true;
        state.mAction = ESM4::ProcessAction::AttackRelease;
        prepared.mCommitted = true;
        if (prepared.mPlayerView) prepared.mPlayerView->commit();
        if (prepared.mNpcView) prepared.mNpcView->commit();
        return true;
    }

    bool OblivionCombatService::notifyBowRelease(
        PreparedBowRelease& release, MWWorld::InventoryStore& inventory)
    {
        auto* prepared = release.mImpl.get();
        if (!prepared || prepared->mOwner != this
            || prepared->mIdentity != mPreparedReleaseIdentity.mValue
            || prepared->mInventory != &inventory || !prepared->mCommitted || prepared->mNotified)
            return false;
        prepared->mNotified = true;
        if (prepared->mBreakUnequip)
            inventory.notifyPreparedUnequip(*prepared->mBreakUnequip);
        if (prepared->mDebitAmmunition)
            inventory.notifyPreparedAmmunitionDebit(*prepared->mAmmunition);
        return true;
    }

    bool OblivionCombatService::cancelBowDraw(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto found = mBowStates.find(actor);
        if (found == mBowStates.end() || found->second.mActionId != id)
            return false;
        clearBowPlaybackAction(actor);
        if (isActionPending(id, actor))
        { mActions.consume(id); mActionOwners.erase(id); }
        mBowStates.erase(found);
        return true;
    }

    bool OblivionCombatService::finishBowPlayback(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto* bow = findBowState(actor);
        return bow && bow->mActionId == id && bow->mReleaseCommitted
            && bow->mProgress.mPhase == ESM4::BowAnimationPhase::End && cancelBowDraw(id, actor);
    }

    float OblivionCombatService::updatePlayerBowTimer(float duration,
        std::int32_t processAction, ESM4::BowAnimationPhase phase)
    {
        (void)playerValues();
        const float next = ESM4::advancePlayerBowTimer(playerBowTimer(), duration, processAction, phase);
        mPlayerBowTimer = next;
        return next;
    }

    float OblivionCombatService::animationClock(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || values->mBase != life->mBase)
            throw std::invalid_argument("native animation clock requires initialized actor authority");
        const auto found = mAnimationClocks.find(actor);
        return found == mAnimationClocks.end() ? 0.f : found->second;
    }

    std::optional<float> OblivionCombatService::findAnimationClock(const ESM::FormKey& actor) const
    {
        const auto found = mAnimationClocks.find(actor);
        return found == mAnimationClocks.end() ? std::nullopt : std::optional(found->second);
    }

    std::weak_ptr<const char> OblivionCombatService::getUpLoadIdentity()
    {
        if (!mGetUpLoadIdentity.mValue) mGetUpLoadIdentity.mValue = std::make_shared<const char>();
        return mGetUpLoadIdentity.mValue;
    }

    float OblivionCombatService::advanceAnimationClock(const ESM::FormKey& actor, float duration)
    {
        const auto clock = ESM4::advanceMeleeAnimationClock(animationClock(actor), duration);
        const auto melee = mMeleeStates.find(actor);
        std::optional<float> firstClock;
        if (melee != mMeleeStates.end() && melee->second.mFirstPerson)
            firstClock = ESM4::advanceMeleeAnimationClock(melee->second.mFirstPerson->mClock, duration);
        mAnimationClocks.insert_or_assign(actor, clock);
        if (firstClock) melee->second.mFirstPerson->mClock = *firstClock;
        return clock;
    }

    bool OblivionCombatService::setMeleeSequenceTiming(std::uint64_t id,
        const ESM::FormKey& actor, const ESM4::MeleeSequenceTiming& timing,
        std::optional<ESM4::RuntimeMeleePoseSnapshot> pose)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike || found->second.mStrike->mActionId != id)
            return false;
        if (!mAnimationClocks.contains(actor))
            throw std::invalid_argument("native sequence timing requires an initialized animation clock");
        auto candidate = *found->second.mStrike;
        candidate.mSequenceTiming = timing;
        candidate.mPoseSnapshot = std::move(pose);
        candidate.validate();
        found->second.mStrike->mSequenceTiming = timing;
        found->second.mStrike->mPoseSnapshot.swap(candidate.mPoseSnapshot);
        return true;
    }

    void OblivionCombatService::setMeleeAiIntent(const ESM::FormKey& actor,
        const ESM4::RuntimeMeleeAiIntent& intent, const MWWorld::ESMStore& store)
    {
        intent.validate();
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        const auto* targetValues = findActorValues(intent.mTarget);
        const auto* targetLife = findActorLife(intent.mTarget);
        if (actor == intent.mTarget || !values || !life || values->mOwner != ESM4::ActorValueOwner::NonPlayer
            || values->mBase != life->mBase || life->mPhase != ESM4::ActorLifePhase::Alive
            || !targetValues || !targetLife || targetValues->mBase != targetLife->mBase
            || targetLife->mPhase != ESM4::ActorLifePhase::Alive)
            throw std::invalid_argument("native melee AI requires distinct Alive nonplayer and target authority");
        // World selects this target from the current directed controller.
        // Symmetric service engagement is separate bookkeeping; in particular
        // stopping another actor does not prove this controller lost its target.
        nonPlayerContentIsCreature(*values, store); // Validate the actual winning actor kind.
        if (resolveCombatPolicy(store, values->mBase, actor).mStyle != intent.mStyle)
            throw std::invalid_argument("native melee AI style does not match the actor's combat policy");
        const auto found = mMeleeStates.find(actor);
        if (found != mMeleeStates.end() && found->second.mAiIntent == intent)
            return;
        if (found != mMeleeStates.end() && found->second.mStrike && !found->second.mAiIntent)
            throw std::invalid_argument("native melee AI cannot take over another owned strike");
        // Allocate and copy the complete candidate before consuming old ownership.
        auto candidate = found == mMeleeStates.end() ? ESM4::RuntimeMeleeState{} : found->second;
        candidate.mAiIntent = intent;
        candidate.mInput = {};
        candidate.mStrike.reset();
        decltype(mMeleeStates) prepared;
        prepared.emplace(actor, std::move(candidate));
        auto node = prepared.extract(prepared.begin());
        if (found == mMeleeStates.end())
            mMeleeStates.insert(std::move(node));
        else
        {
            clearMeleeAiIntent(actor);
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
            std::swap(found->second, node.mapped());
        }
    }

    void OblivionCombatService::setMeleeInput(const ESM::FormKey& actor, const ESM4::RuntimeMeleeInput& input)
    {
        input.validate();
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || values->mBase != life->mBase || life->mPhase != ESM4::ActorLifePhase::Alive)
            throw std::invalid_argument("native melee input requires initialized Alive actor authority");
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end())
            mMeleeStates.emplace(actor, ESM4::RuntimeMeleeState{input, {}});
        else
            found->second.mInput = input;
    }

    namespace
    {
        template <class View>
        OblivionMeleeSlot3Source slot3Source(const View* view, bool first)
        {
            if (!view) return {};
            const auto strikeSource = [&](const ESM4::RuntimeMeleeStrike& strike, bool passive) {
                return OblivionMeleeSlot3Source{strike.mActionId, strike.mAnimationGroup, strike.mAnimationTime,
                    strike.mSequenceTiming ? &*strike.mSequenceTiming : nullptr,
                    strike.mPoseSnapshot ? &*strike.mPoseSnapshot : nullptr, passive || strike.mContactCommitted,
                    strike.mInactive || strike.mRetirement.has_value() || (!passive && first
                        && (strike.mKind >= ESM4::MeleeStrikeKind::StandingPower
                            ? strike.mPowerPhase == ESM4::PowerMeleePhase::End
                            : strike.mOrdinaryPhase == ESM4::OrdinaryMeleePhase::End))};
            };
            const auto reactionSource = [](const ESM4::RuntimeMeleeReaction& reaction) {
                return OblivionMeleeSlot3Source{reaction.mContactId, reaction.mAnimationGroup, reaction.mAnimationTime,
                    &reaction.mSequenceTiming, reaction.mPoseSnapshot ? &*reaction.mPoseSnapshot : nullptr,
                    true, reaction.mInactive || reaction.mRetirement.has_value(), reaction.mKind};
            };
            if (view->mPassiveSequence)
                return std::visit([&](const auto& sequence) {
                    if constexpr (std::is_same_v<std::decay_t<decltype(sequence)>, ESM4::RuntimeMeleeStrike>)
                        return strikeSource(sequence, true);
                    else return reactionSource(sequence);
                }, view->mPassiveSequence->mSequence);
            if (view->mStrike) return strikeSource(*view->mStrike, false);
            if (view->mReaction && view->mReaction->mKind != ESM4::MeleeReactionKind::Stagger)
                return reactionSource(*view->mReaction);
            return {};
        }
    }

    OblivionMeleeSlot3Source oblivionMeleeSlot3Source(const ESM4::RuntimeMeleeState* view)
    {
        return slot3Source(view, false);
    }

    OblivionMeleeSlot3Source oblivionMeleeSlot3Source(const ESM4::RuntimeFirstPersonMeleeState* view)
    {
        return slot3Source(view, true);
    }

    ESM4::RuntimeMeleeState OblivionCombatService::prepareMeleeStrikeState(const ESM::FormKey& actor,
        ESM4::MeleeStrikeKind kind, std::string_view animationGroup, float playbackSpeed,
        const ESM::FormKey& weaponBase, std::optional<OblivionMeleeStrikeViews> views) const
    {
        if (mBowStates.contains(actor) || mSpellCasts.contains(actor))
            throw std::invalid_argument("native melee strike cannot replace owned bow or spell playback");
        ESM4::RuntimeMeleeStrike strike{1, kind, weaponBase, std::string(animationGroup), playbackSpeed, 0, false};
        if (kind >= ESM4::MeleeStrikeKind::StandingPower) strike.mPowerPhase = ESM4::PowerMeleePhase::Start;
        const bool counter = kind == ESM4::MeleeStrikeKind::Counter;
        if (counter) strike.mSequenceTiming.emplace();
        strike.validate();
        const auto counterValues = mActorValues.find(actor);
        const auto* life = findActorLife(actor);
        if (counter && (counterValues == mActorValues.end() || counterValues->second.mProcess != ESM4::ActorValueProcess::Active
                || !life || life->mPhase != ESM4::ActorLifePhase::Alive))
            throw std::invalid_argument("native counter requires a live active owner");
        const auto found = mMeleeStates.find(actor);
        const auto* previous = found == mMeleeStates.end() ? nullptr : &found->second;
        if (previous && previous->mDodge)
            throw std::invalid_argument("native melee strike cannot replace an owned blocking dodge");
        if (previous && ((previous->mReaction && (!counter || !views
                    || previous->mReaction->mKind != ESM4::MeleeReactionKind::BlockHit))
                || (previous->mFirstPerson && previous->mFirstPerson->mReaction && (!counter || !views
                    || previous->mFirstPerson->mReaction->mKind != ESM4::MeleeReactionKind::BlockHit))))
            throw std::invalid_argument("native melee strike cannot replace an owned reaction");
        if (!views && previous && (previous->mStrike
                || (previous->mFirstPerson && previous->mFirstPerson->mStrike)))
            throw std::invalid_argument("native melee strike must finish or cancel before replacement");
        if (!views && previous && (previous->mPassiveSequence
                || (previous->mFirstPerson && previous->mFirstPerson->mPassiveSequence)))
            throw std::invalid_argument("native passive slot3 requires an activation packet before replacement");
        auto candidate = previous ? *previous : ESM4::RuntimeMeleeState{};
        const auto fresh = [&](ESM4::RuntimeMeleeStrike& incoming) {
            incoming.mActionId = 1;
            incoming.validate();
            if (!incoming.mSequenceTiming) throw std::invalid_argument("native paired strike has no timing");
            const auto& timing = *incoming.mSequenceTiming;
            const bool capturedOffset = incoming.mPoseSnapshot && timing.mOffset
                && std::bit_cast<std::uint32_t>(*timing.mOffset) == 0;
            if (incoming.mKind != kind || incoming.mWeaponBase != weaponBase || incoming.mPlaybackSpeed != playbackSpeed
                || incoming.mContactCommitted || incoming.mOrdinaryPhase != ESM4::OrdinaryMeleePhase::Start
                || (incoming.mPowerPhase && incoming.mPowerPhase != ESM4::PowerMeleePhase::Start)
                || timing.mOffset.has_value() != bool(capturedOffset) || timing.mLastInput || timing.mEaseStart
                || timing.mWeightedTime != 0 || timing.mOutputTime != 0 || timing.mEaseEnd < 0
                || timing.mEasing != (timing.mEaseEnd > 0))
                throw std::invalid_argument("native paired strike requires fresh playback history");
        };
        const auto outgoing = [&](const OblivionMeleeSlot3Source& old, const ESM4::RuntimeMeleeStrike& incoming,
                                  const std::optional<ESM4::RuntimeRetiringMeleeSequence>& requested,
                                  std::vector<ESM4::RuntimeRetiringMeleeSequence>& retiring) {
            if (old && (old.mCauseConsumed ? !isActionConsumed(old.mCause) : !isActionPending(old.mCause, actor)))
                throw std::invalid_argument("native outgoing strike lost its causal action");
            const bool steady = old && !old.mInactive && old.mTiming && old.mTiming->mOffset
                && !old.mTiming->mEasing && !old.mPose && old.mGroup != incoming.mAnimationGroup;
            const bool crossfade = steady && incoming.mSequenceTiming->mEasing;
            if (requested.has_value() != crossfade || (incoming.mSequenceTiming->mEasing
                    && incoming.mPoseSnapshot.has_value() == crossfade))
                throw std::invalid_argument("native strike activation lost its capture/crossfade contract");
            for (const auto& sequence : retiring)
                if (sequence.mAnimationGroup == incoming.mAnimationGroup
                    || (requested && sequence.mAnimationGroup == requested->mAnimationGroup))
                    throw std::invalid_argument("native strike activation collides with an outgoing sequence");
            if (requested)
            {
                const ESM4::RuntimeRetiringMeleeSequence expected{old.mCause, std::string(old.mGroup),
                    old.mAnimationTime, *old.mTiming, {incoming.mSequenceTiming->mEaseEnd, {}}};
                if (*requested != expected)
                    throw std::invalid_argument("native outgoing strike changed owned history");
                retiring.push_back(expected);
            }
        };
        const auto preserveDetachedCounter = [&](const auto* old, std::string_view group, auto& history) {
            if (!old || !old->mStrike || !old->mStrike->mRetirement || old->mStrike->mInactive
                || old->mStrike->mAnimationGroup == group) return;
            const auto& source = *old->mStrike;
            if (std::any_of(history.begin(), history.end(), [&](const auto& layer) {
                    return layer.mAnimationGroup == source.mAnimationGroup; }))
                throw std::invalid_argument("duplicate cached counter retirement");
            history.push_back({source.mActionId, source.mAnimationGroup, source.mAnimationTime,
                *source.mSequenceTiming, *source.mRetirement});
        };
        if (views)
        {
            const auto* values = findActorValues(actor);
            const bool player = values && values->mOwner == ESM4::ActorValueOwner::Player;
            if (!values || views->mFirstPerson.has_value() != player
                || (!player && (candidate.mFirstPerson || views->mFirstPersonOutgoing)))
                throw std::invalid_argument("native strike activation changed actor view ownership");
            fresh(views->mBody);
            if (views->mBody.mAnimationGroup != animationGroup)
                throw std::invalid_argument("native strike activation changed selected body group");
            if (views->mFirstPerson)
            {
                auto& first = *views->mFirstPerson;
                if (first.mReaction || !first.mStrike || first.mPassiveSequence || !first.mRetiringSequences.empty()
                    || !first.mHeldBlocks.empty())
                    throw std::invalid_argument("native paired strike requires fresh Player view ownership");
                fresh(*first.mStrike);
                const float clock = candidate.mFirstPerson ? candidate.mFirstPerson->mClock : animationClock(actor);
                if (std::bit_cast<std::uint32_t>(first.mClock) != std::bit_cast<std::uint32_t>(clock))
                    throw std::invalid_argument("native paired strike changed first-person clock");
                first.validate();
                if (candidate.mFirstPerson)
                {
                    first.mRetiringSequences = candidate.mFirstPerson->mRetiringSequences;
                    first.mHeldBlocks = candidate.mFirstPerson->mHeldBlocks;
                }
                preserveDetachedCounter(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr,
                    first.mStrike->mAnimationGroup, first.mRetiringSequences);
                outgoing(oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                    *first.mStrike, views->mFirstPersonOutgoing, first.mRetiringSequences);
            }
            preserveDetachedCounter(previous, views->mBody.mAnimationGroup, candidate.mRetiringSequences);
            outgoing(oblivionMeleeSlot3Source(previous), views->mBody, views->mBodyOutgoing, candidate.mRetiringSequences);
            candidate.mReaction.reset();
            candidate.mStrike = std::move(views->mBody);
            candidate.mFirstPerson = std::move(views->mFirstPerson);
            candidate.mPassiveSequence.reset();
        }
        else candidate.mStrike = std::move(strike);
        candidate.validate();
        return candidate;
    }

    std::uint64_t OblivionCombatService::beginMeleeStrike(const ESM::FormKey& actor,
        ESM4::MeleeStrikeKind kind, std::string_view animationGroup, float playbackSpeed,
        const ESM::FormKey& weaponBase, std::optional<OblivionMeleeStrikeViews> views)
    {
        auto candidate = prepareMeleeStrikeState(actor, kind, animationGroup, playbackSpeed, weaponBase, std::move(views));
        const bool counter = kind == ESM4::MeleeStrikeKind::Counter;
        const auto counterValues = mActorValues.find(actor);
        const auto found = mMeleeStates.find(actor);
        const auto* previous = found == mMeleeStates.end() ? nullptr : &found->second;
        decltype(mAnimationClocks) counterClock;
        if (counter && !mAnimationClocks.contains(actor)) counterClock.emplace(actor, 0.f);
        // All copies, list growth and validation precede allocation/consumption.
        decltype(mMeleeStates) prepared;
        prepared.emplace(actor, std::move(candidate));
        auto node = prepared.extract(prepared.begin());
        const auto oldId = previous && previous->mStrike ? previous->mStrike->mActionId : 0;
        const bool replacedCounter = previous && previous->mStrike
            && previous->mStrike->mKind == ESM4::MeleeStrikeKind::Counter;
        const auto id = allocateAction(actor);
        if (oldId && isActionPending(oldId, actor)) consumeContactAction(oldId, actor);
        node.mapped().mStrike->mActionId = id;
        if (node.mapped().mFirstPerson && node.mapped().mFirstPerson->mStrike)
            node.mapped().mFirstPerson->mStrike->mActionId = id;
        if (!previous) mMeleeStates.insert(std::move(node));
        else
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
            std::swap(found->second, node.mapped());
        }
        if (counter && !counterClock.empty()) mAnimationClocks.insert(counterClock.extract(counterClock.begin()));
        if (counter || replacedCounter) counterValues->second.mProcessAction = ESM4::ProcessAction::AttackWindup;
        return id;
    }

    bool OblivionCombatService::updateMeleeAnimation(std::uint64_t id,
        const ESM::FormKey& actor, float time)
    {
        if (!std::isfinite(time) || time < 0)
            throw std::invalid_argument("invalid native melee animation time");
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike || found->second.mStrike->mActionId != id)
            return false;
        auto& strike = *found->second.mStrike;
        if (time < strike.mAnimationTime)
            throw std::invalid_argument("native melee animation cannot rewind a strike");
        strike.mAnimationTime = time;
        return true;
    }

    bool OblivionCombatService::advanceOrdinaryMeleePhase(std::uint64_t id,
        const ESM::FormKey& actor, float sequenceOffset, float animationClock,
        const std::array<float, 4>& keyTimes)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike
            || found->second.mStrike->mActionId != id)
            return false;
        auto& strike = *found->second.mStrike;
        if (strike.mKind != ESM4::MeleeStrikeKind::Left && strike.mKind != ESM4::MeleeStrikeKind::Right)
            return false; // Power variants use a different native key layout.
        const auto next = ESM4::advanceOrdinaryMeleePhase(
            strike.mOrdinaryPhase, sequenceOffset, animationClock, keyTimes);
        strike.mOrdinaryPhase = next; // All validation precedes publication.
        return true;
    }

    bool OblivionCombatService::advanceOrdinaryMeleeSequence(std::uint64_t id,
        const ESM::FormKey& actor, float duration, float frequency, float begin, float end,
        const std::array<float, 4>& keyTimes, bool freezeClock)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike
            || found->second.mStrike->mActionId != id)
            return false;
        if (found->second.mFirstPerson && found->second.mFirstPerson->mStrike)
            throw std::invalid_argument("paired native strike requires per-view frame preparation");
        auto& strike = *found->second.mStrike;
        if (strike.mKind > ESM4::MeleeStrikeKind::Right || !strike.mSequenceTiming)
            return false;
        const auto clock = mAnimationClocks.find(actor);
        if (clock == mAnimationClocks.end())
            throw std::invalid_argument("ordinary sequence frame requires its actor clock");
        const auto next = ESM4::advanceOrdinaryMeleeFrame(
            {clock->second, strike.mOrdinaryPhase, *strike.mSequenceTiming}, duration,
            strike.mPlaybackSpeed, frequency, begin, end, keyTimes, freezeClock,
            strike.mPoseSnapshot ? std::optional(strike.mPoseSnapshot->mDestinationFrame) : std::nullopt);
        const std::optional<float> firstClock = found->second.mFirstPerson
            ? std::optional(ESM4::advanceMeleeAnimationClock(found->second.mFirstPerson->mClock,
                freezeClock ? 0.f : duration)) : std::nullopt;
        auto candidate = strike;
        candidate.mOrdinaryPhase = next.mPhase;
        candidate.mSequenceTiming = next.mTiming;
        if (!next.mTiming.mEasing) candidate.mPoseSnapshot.reset();
        candidate.validate();
        static_assert(std::is_nothrow_copy_assignable_v<ESM4::MeleeSequenceTiming>);
        clock->second = next.mClock;
        if (firstClock) found->second.mFirstPerson->mClock = *firstClock;
        strike.mOrdinaryPhase = next.mPhase;
        strike.mSequenceTiming = next.mTiming;
        if (!next.mTiming.mEasing) strike.mPoseSnapshot.reset();
        return true;
    }

    bool OblivionCombatService::isOrdinaryMeleeContactPending(std::uint64_t id,
        const ESM::FormKey& actor) const
    {
        const auto* state = findMeleeState(actor);
        const auto* life = findActorLife(actor);
        return state && state->mStrike && state->mStrike->mActionId == id
            && state->mStrike->mKind <= ESM4::MeleeStrikeKind::Right
            && state->mStrike->mOrdinaryPhase == ESM4::OrdinaryMeleePhase::Contact
            && !state->mStrike->mContactCommitted && isActionPending(id, actor)
            && life && life->mPhase == ESM4::ActorLifePhase::Alive;
    }

    bool OblivionCombatService::advancePowerMeleeSequence(std::uint64_t id,
        const ESM::FormKey& actor, float duration, float frequency, float begin, float end,
        const std::array<float, 3>& keyTimes, bool freezeClock, float retirementDuration)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike
            || found->second.mStrike->mActionId != id)
            return false;
        if (found->second.mFirstPerson && found->second.mFirstPerson->mStrike)
            throw std::invalid_argument("paired native strike requires per-view frame preparation");
        auto& strike = *found->second.mStrike;
        if (strike.mKind < ESM4::MeleeStrikeKind::StandingPower || !strike.mSequenceTiming)
            return false;
        const auto clock = mAnimationClocks.find(actor);
        if (clock == mAnimationClocks.end())
            throw std::invalid_argument("power sequence frame requires its actor clock");
        const ESM4::PowerMeleeFrame previous{clock->second,
            strike.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start), *strike.mSequenceTiming};
        const auto transition = strike.mPoseSnapshot ? std::optional(strike.mPoseSnapshot->mDestinationFrame) : std::nullopt;
        const auto next = [&]() -> ESM4::CounterMeleeFrame {
            if (strike.mKind == ESM4::MeleeStrikeKind::Counter)
                return ESM4::advanceCounterMeleeFrame({previous.mClock, previous.mPhase, previous.mTiming,
                    strike.mRetirement, strike.mInactive}, duration, frequency, begin, end, keyTimes,
                    freezeClock, transition, retirementDuration);
            const auto power = ESM4::advancePowerMeleeFrame(previous, duration, strike.mPlaybackSpeed,
                frequency, begin, end, keyTimes, freezeClock, transition);
            return {power.mClock, power.mPhase, power.mTiming};
        }();
        const std::optional<float> firstClock = found->second.mFirstPerson
            ? std::optional(ESM4::advanceMeleeAnimationClock(found->second.mFirstPerson->mClock,
                freezeClock ? 0.f : duration)) : std::nullopt;
        auto candidate = strike;
        candidate.mPowerPhase = next.mPhase;
        // Earlier schemas had only the ordinary phase field. It never owned
        // native power timing; discard it when adopting the three-stage path.
        candidate.mOrdinaryPhase = ESM4::OrdinaryMeleePhase::Start;
        candidate.mSequenceTiming = next.mTiming;
        candidate.mRetirement = next.mRetirement; candidate.mInactive = next.mInactive;
        if (!next.mTiming.mEasing) candidate.mPoseSnapshot.reset();
        candidate.validate();
        clock->second = next.mClock;
        if (firstClock) found->second.mFirstPerson->mClock = *firstClock;
        strike.mPowerPhase = next.mPhase;
        strike.mOrdinaryPhase = candidate.mOrdinaryPhase;
        strike.mSequenceTiming = next.mTiming;
        strike.mRetirement = next.mRetirement; strike.mInactive = next.mInactive;
        if (!next.mTiming.mEasing) strike.mPoseSnapshot.reset();
        return true;
    }

    bool OblivionCombatService::isMeleeContactPending(std::uint64_t id, const ESM::FormKey& actor) const
    {
        const auto* state = findMeleeState(actor);
        if (!state || !state->mStrike || state->mStrike->mKind < ESM4::MeleeStrikeKind::StandingPower)
            return isOrdinaryMeleeContactPending(id, actor);
        const auto& strike = *state->mStrike;
        const auto* life = findActorLife(actor);
        return strike.mActionId == id && strike.mPowerPhase == ESM4::PowerMeleePhase::Contact
            && !strike.mContactCommitted && isActionPending(id, actor)
            && life && life->mPhase == ESM4::ActorLifePhase::Alive;
    }

    bool OblivionCombatService::bindMeleePlayback(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto* state = findMeleeState(actor);
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!state || !state->mStrike || state->mStrike->mActionId != id || !values
            || values->mProcess != ESM4::ActorValueProcess::Active || !values->mProcessAction
            || (*values->mProcessAction != ESM4::ProcessAction::Idle
                && *values->mProcessAction != ESM4::ProcessAction::AttackWindup
                && *values->mProcessAction
                    != (state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter ? ESM4::ProcessAction::Block
                                                                                : ESM4::ProcessAction::AttackRelease))
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return false;
        const std::int16_t code = state->mStrike->processAction();
        const auto previous = *values->mProcessAction;
        setProcessAction(actor, code);
        if (previous != code)
            Log(Debug::Verbose) << "M15 melee action: actor=" << actor.serialize() << " id=" << id << " action=" << code;
        return true;
    }

    void OblivionMeleeSequenceMetadata::validate() const
    {
        for (float value : {mFrequency, mBegin, mEnd, mTimelineBegin, mTimelineEnd, mRetirementDuration})
            if (!std::isfinite(value)) throw std::invalid_argument("nonfinite native melee sequence metadata");
        if (mGroup.empty() || mFrequency <= 0 || mEnd < mBegin || mTimelineBegin < 0
            || mTimelineEnd <= mTimelineBegin || !std::isfinite(mEnd - mBegin)
            || !std::isfinite(mTimelineEnd - mTimelineBegin))
            throw std::invalid_argument("invalid native melee sequence metadata");
        if ((mCycle != ESM4::MeleeSequenceCycle::Clamp && mCycle != ESM4::MeleeSequenceCycle::Loop)
            || (mCycle == ESM4::MeleeSequenceCycle::Loop && (mReactionKeys || mOrdinaryKeys || mPowerKeys)))
            throw std::invalid_argument("unsupported native melee metadata cycle or phase protocol");
        if (mReactionKeys) (void)ESM4::advanceReactionSlot(false, 0, 0, *mReactionKeys);
        if (mOrdinaryKeys) (void)ESM4::advanceOrdinaryMeleePhase(ESM4::OrdinaryMeleePhase::Start, 0, 0, *mOrdinaryKeys);
        if (mPowerKeys) (void)ESM4::advancePowerMeleePhase(ESM4::PowerMeleePhase::Start, 0, 0, *mPowerKeys);
    }

    float OblivionMeleeSequenceMetadata::rendererTime(float time) const
    {
        if (time <= mBegin) return mTimelineBegin;
        if (time >= mEnd) return mTimelineEnd;
        const float fraction = (time - mBegin) / (mEnd - mBegin);
        return mTimelineBegin + fraction * (mTimelineEnd - mTimelineBegin);
    }

    void OblivionMeleeSlot0Source::validate() const
    {
        OblivionMeleeSequenceMetadata source{mGroup, mFrequency, mBegin, mEnd, mTimelineBegin, mTimelineEnd};
        source.mCycle = mCycle;
        source.validate();
        if (!ESM4::nativeLocomotionSequenceGroup(mSequenceName, mGroup)
            || !std::isfinite(mClock) || mClock < 0 || !std::isfinite(mAnimationTime)
            || mAnimationTime < mTimelineBegin || mAnimationTime > mTimelineEnd)
            throw std::invalid_argument("invalid native slot0 adoption sample");
    }

    void OblivionMeleeSlot1Source::validate() const
    {
        OblivionMeleeSequenceMetadata source{mGroup, mFrequency, mBegin, mEnd, mTimelineBegin, mTimelineEnd};
        source.mCycle = mCycle;
        source.validate();
        if (mCycle != ESM4::MeleeSequenceCycle::Loop
            || !ESM4::nativeHeldBlockSequenceGroup(mSequenceName, mGroup)
            || !std::isfinite(mClock) || mClock < 0 || !std::isfinite(mAnimationTime)
            || mAnimationTime < mTimelineBegin || mAnimationTime > mTimelineEnd)
            throw std::invalid_argument("invalid native slot1 adoption sample");
    }

    void OblivionHeldBlockActivation::validate() const
    {
        mSource.validate();
        if (!std::isfinite(mDuration) || mDuration < 0 || (mDuration > 0) != mPose.has_value())
            throw std::invalid_argument("invalid native held-block activation branch");
        if (mPose)
        {
            mPose->validate();
            if (mPose->mDestinationFrame != 0)
                throw std::invalid_argument("native held-block activation requires requested frame0");
        }
    }

    namespace
    {
        template <class View>
        bool hasAdvancingHeldBlock(const View& view)
        {
            return std::any_of(view.mHeldBlocks.begin(), view.mHeldBlocks.end(),
                [](const auto& held) { return !held.mInactive; });
        }

        template <class View>
        auto residentHeldBlock(View& view)
        {
            return std::find_if(view.mHeldBlocks.begin(), view.mHeldBlocks.end(),
                [](const auto& held) { return held.resident(); });
        }

        void deactivateHeldBlockTiming(ESM4::MeleeSequenceTiming& timing, float frequency)
        {
            timing = ESM4::deactivateNativeSequenceTiming(timing, frequency);
        }
    }

    static bool cancelHeldBlockResidents(ESM4::RuntimeMeleeState& state,
        std::span<const OblivionMeleeSequenceMetadata> sources)
    {
        for (const auto& source : sources) source.validate();
        std::vector<bool> used(sources.size(), false);
        bool changed = false;
        const auto cancel = [&](auto& view, bool first) {
            for (auto& held : view.mHeldBlocks)
            {
                if (!held.resident()) continue;
                std::optional<std::size_t> match;
                for (std::size_t i = 0; i < sources.size(); ++i)
                    if (sources[i].mFirstPerson == first
                        && Misc::StringUtils::ciEqual(sources[i].mGroup, held.mAnimationGroup))
                    {
                        if (match || sources[i].mCycle != ESM4::MeleeSequenceCycle::Loop)
                            throw std::invalid_argument("ambiguous resident held cancellation source");
                        match = i;
                    }
                if (!match) throw std::invalid_argument("missing resident held cancellation source");
                deactivateHeldBlockTiming(held.mSequenceTiming, sources[*match].mFrequency);
                held.mSequenceTiming.mEasing = false;
                held.mPoseSnapshot.reset();
                held.mInactive = true;
                used[*match] = true;
                changed = true;
            }
        };
        cancel(state, false);
        if (state.mFirstPerson) cancel(*state.mFirstPerson, true);
        if (std::find(used.begin(), used.end(), false) != used.end())
            throw std::invalid_argument("unowned resident held cancellation source");
        state.validate();
        return changed;
    }

    static bool releaseHeldBlockResidents(ESM4::RuntimeMeleeState& state, bool player, bool firstPersonActive,
        float duration, std::span<const OblivionMeleeSequenceMetadata> sources)
    {
        if ((!player && (firstPersonActive || state.mFirstPerson)) || (firstPersonActive && !state.mFirstPerson))
            return false;
        const auto& active = firstPersonActive ? state.mFirstPerson->mHeldBlocks : state.mHeldBlocks;
        const auto held = std::find_if(active.begin(), active.end(), [](const auto& entry) { return entry.resident(); });
        if (held == active.end() || held->mSequenceTiming.mEasing) return false;
        if (!std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("invalid native held-block release duration");
        const auto sourceFor = [&](std::string_view group, bool first) -> const auto& {
            const OblivionMeleeSequenceMetadata* match = nullptr;
            for (const auto& source : sources)
            {
                source.validate();
                if (!Misc::StringUtils::ciEqual(source.mGroup, group) || source.mFirstPerson != first) continue;
                if (match || source.mCycle != ESM4::MeleeSequenceCycle::Loop)
                    throw std::invalid_argument("ambiguous native held-block release source");
                match = &source;
            }
            if (!match) throw std::invalid_argument("missing native held-block release source");
            return *match;
        };
        const auto release = [&](auto& view, bool first) {
            auto current = residentHeldBlock(view);
            if (current == view.mHeldBlocks.end()) return;
            // Hold the frozen pose through the fade.
            const auto& source = sourceFor(current->mAnimationGroup, first);
            if (duration == 0 || (player && firstPersonActive && !first))
            {
                deactivateHeldBlockTiming(current->mSequenceTiming, source.mFrequency);
                current->mInactive = true;
                current->mPoseSnapshot.reset();
            }
            else
            {
                current->mRetirement = ESM4::RuntimeReactionRetirement{duration, {}};
                current->mSequenceTiming.mEaseStart.reset();
                current->mSequenceTiming.mEaseEnd = duration;
            }
            current->mSequenceTiming.mEasing = false;
        };
        release(state, false);
        if (state.mFirstPerson) release(*state.mFirstPerson, true);
        state.validate();
        return true;
    }

    template <class Source>
    static ESM4::RuntimeRetiringMeleeSequence adoptRetiringMeleeSample(
        const Source& sample, std::uint64_t cause, float duration)
    {
        sample.validate();
        // The legacy adapter exposes the current sampled phase, not NI's past
        // lap count. Adopt that actual phase as a canonical unwrapped baseline.
        // All following offset/input/weighted history is retained across saves.
        const float fraction = (sample.mAnimationTime - sample.mTimelineBegin)
            / (sample.mTimelineEnd - sample.mTimelineBegin);
        const float nativeTime = sample.mAnimationTime <= sample.mTimelineBegin ? sample.mBegin
            : sample.mAnimationTime >= sample.mTimelineEnd ? sample.mEnd
            : sample.mBegin + fraction * (sample.mEnd - sample.mBegin);
        ESM4::MeleeSequenceTiming timing{.mOffset = ESM4::initialMeleeSequenceOffset(sample.mClock),
            .mEaseStart = nativeTime, .mLastInput = 0.f, .mWeightedTime = nativeTime, .mOutputTime = nativeTime};
        timing = ESM4::updateMeleeSequenceTiming(timing, sample.mClock, sample.mFrequency,
            sample.mBegin, sample.mEnd, {}, sample.mCycle);
        const OblivionMeleeSequenceMetadata source{sample.mGroup, sample.mFrequency, sample.mBegin,
            sample.mEnd, sample.mTimelineBegin, sample.mTimelineEnd};
        // Canonicalize the coordinate roundtrip before enforcing monotonic
        // clamp playback; inverse remapping can otherwise lose one float step.
        ESM4::RuntimeRetiringMeleeSequence result{cause, sample.mGroup, source.rendererTime(timing.mOutputTime),
            timing, {duration, {}}};
        result.validate();
        return result;
    }

    ESM4::RuntimeRetiringMeleeSequence OblivionMeleeSlot0Source::retire(std::uint64_t cause, float duration) const
    {
        return adoptRetiringMeleeSample(*this, cause, duration);
    }

    ESM4::RuntimeRetiringMeleeSequence OblivionMeleeSlot1Source::retire(std::uint64_t cause, float duration) const
    {
        return adoptRetiringMeleeSample(*this, cause, duration);
    }

    struct OblivionCombatService::PreparedMeleeReactionFrame::Data
    {
        OblivionCombatService* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        ESM::FormKey mActor;
        ESM4::RuntimeActorValues mValues;
        ESM4::RuntimeActorLife mLife;
        ESM4::RuntimeMeleeState mExpected, mNext;
        float mClock = 0, mNextClock = 0;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedMeleeReactionFrame::PreparedMeleeReactionFrame(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    OblivionCombatService::PreparedMeleeReactionFrame::~PreparedMeleeReactionFrame() = default;

    bool OblivionCombatService::PreparedMeleeReactionFrame::isValid() const noexcept
    {
        if (!mData || mData->mCommitted || mData->mIdentity.expired()) return false;
        const auto& data = *mData;
        const auto& owner = *data.mOwner;
        const auto* state = owner.findMeleeState(data.mActor);
        const auto* values = owner.findActorValues(data.mActor);
        const auto* life = owner.findActorLife(data.mActor);
        const auto clock = owner.mAnimationClocks.find(data.mActor);
        if (!state || !values || !life || *state != data.mExpected || *values != data.mValues
            || *life != data.mLife || clock == owner.mAnimationClocks.end()
            || std::bit_cast<std::uint32_t>(clock->second) != std::bit_cast<std::uint32_t>(data.mClock))
            return false;
        if (state->mFirstPerson
            && std::bit_cast<std::uint32_t>(state->mFirstPerson->mClock)
                != std::bit_cast<std::uint32_t>(data.mExpected.mFirstPerson->mClock))
            return false;
        if (state->mDodge && !owner.isActionConsumed(state->mDodge->mActionId)) return false;
        if (state->mReaction && !owner.isActionConsumed(state->mReaction->mContactId)) return false;
        if (state->mFirstPerson && state->mFirstPerson->mReaction
            && !owner.isActionConsumed(state->mFirstPerson->mReaction->mContactId)) return false;
        if (state->mPassiveSequence && !owner.isActionConsumed(state->mPassiveSequence->cause())) return false;
        if (state->mFirstPerson && state->mFirstPerson->mPassiveSequence
            && !owner.isActionConsumed(state->mFirstPerson->mPassiveSequence->cause())) return false;
        if (state->mFirstPerson)
            for (const auto& sequence : state->mFirstPerson->mRetiringSequences)
                if (!owner.isActionConsumed(sequence.mContactId)) return false;
        for (const auto& sequence : state->mRetiringSequences)
            if (!owner.isActionConsumed(sequence.mContactId)) return false;
        if (state->mStrike && (state->mStrike->mContactCommitted
                ? !owner.isActionConsumed(state->mStrike->mActionId)
                : !owner.isActionPending(state->mStrike->mActionId, data.mActor))) return false;
        if (state->mFirstPerson && state->mFirstPerson->mStrike)
        {
            const auto& strike = *state->mFirstPerson->mStrike;
            if (strike.mContactCommitted ? !owner.isActionConsumed(strike.mActionId)
                : !owner.isActionPending(strike.mActionId, data.mActor)) return false;
        }
        return true;
    }

    float OblivionCombatService::PreparedMeleeReactionFrame::clock() const
    {
        if (!isValid()) throw std::invalid_argument("stale native melee reaction frame");
        return mData->mNextClock;
    }

    const ESM4::RuntimeMeleeState& OblivionCombatService::PreparedMeleeReactionFrame::state() const
    {
        if (!isValid()) throw std::invalid_argument("stale native melee reaction frame");
        return mData->mNext;
    }

    std::unique_ptr<OblivionCombatService::PreparedMeleeReactionFrame>
    OblivionCombatService::prepareMeleeReactionFrame(const ESM::FormKey& actor, float duration,
        std::span<const OblivionMeleeSequenceMetadata> metadata, bool freezeClock)
    {
        const auto* state = findMeleeState(actor);
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!state || (!state->mDodge && !state->mReaction && !state->mPassiveSequence
                && !(state->mStrike && (state->mStrike->mPoseSnapshot
                    || state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter)) && state->mRetiringSequences.empty() && !hasAdvancingHeldBlock(*state)
                && (!state->mFirstPerson || (!state->mFirstPerson->mReaction
                    && !state->mFirstPerson->mStrike && !state->mStrike && !state->mFirstPerson->mPassiveSequence
                    && state->mFirstPerson->mRetiringSequences.empty() && !hasAdvancingHeldBlock(*state->mFirstPerson)))) || !values || !life
            || values->mProcess != ESM4::ActorValueProcess::Active || life->mPhase != ESM4::ActorLifePhase::Alive)
            return {};
        using SourceKey = std::pair<bool, std::string_view>;
        std::map<SourceKey, const OblivionMeleeSequenceMetadata*> sources;
        for (const auto& source : metadata)
        {
            source.validate();
            if (!sources.emplace(SourceKey{source.mFirstPerson, source.mGroup}, &source).second)
                throw std::invalid_argument("ambiguous native melee frame metadata");
        }
        const auto sourceFor = [&](std::string_view group, bool firstPerson = false) -> const auto& {
            const auto found = sources.find(SourceKey{firstPerson, group});
            if (found == sources.end()) throw std::invalid_argument("missing native melee frame metadata");
            return *found->second;
        };
        const auto clock = mAnimationClocks.find(actor);
        if (clock == mAnimationClocks.end()) throw std::invalid_argument("native melee reaction has no actor clock");
        const float nextClock = ESM4::advanceMeleeAnimationClock(clock->second, freezeClock ? 0.f : duration);
        // Validate duration even when the native mode5 clock is frozen.
        (void)ESM4::advanceMeleeAnimationClock(clock->second, duration);
        auto next = *state;
        if (next.mFirstPerson)
        {
            const float previous = next.mFirstPerson->mClock;
            next.mFirstPerson->mClock = ESM4::advanceMeleeAnimationClock(previous, freezeClock ? 0.f : duration);
            (void)ESM4::advanceMeleeAnimationClock(previous, duration);
        }
        const auto updateStrike = [&](ESM4::RuntimeMeleeStrike& strike, float previousClock, bool first) {
            if (!strike.mSequenceTiming) throw std::invalid_argument("native owned strike has no timing");
            if (first && (strike.mKind == ESM4::MeleeStrikeKind::Counter ? strike.mInactive
                    : strike.mKind >= ESM4::MeleeStrikeKind::StandingPower
                        ? strike.mPowerPhase == ESM4::PowerMeleePhase::End
                        : strike.mOrdinaryPhase == ESM4::OrdinaryMeleePhase::End)) return;
            const auto& source = sourceFor(strike.mAnimationGroup, first);
            if (strike.mKind >= ESM4::MeleeStrikeKind::StandingPower)
            {
                if (!source.mPowerKeys) throw std::invalid_argument("native power strike has no phase keys");
                const ESM4::PowerMeleeFrame previous{previousClock,
                    strike.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start), *strike.mSequenceTiming};
                const auto transition = strike.mPoseSnapshot
                    ? std::optional(strike.mPoseSnapshot->mDestinationFrame) : std::nullopt;
                const auto frame = [&]() -> ESM4::CounterMeleeFrame {
                    if (strike.mKind == ESM4::MeleeStrikeKind::Counter)
                        return ESM4::advanceCounterMeleeFrame({previous.mClock, previous.mPhase, previous.mTiming,
                            strike.mRetirement, strike.mInactive}, duration, source.mFrequency, source.mBegin,
                            source.mEnd, *source.mPowerKeys, freezeClock, transition, source.mRetirementDuration);
                    const auto power = ESM4::advancePowerMeleeFrame(previous, duration, strike.mPlaybackSpeed,
                        source.mFrequency, source.mBegin, source.mEnd, *source.mPowerKeys, freezeClock, transition);
                    return {power.mClock, power.mPhase, power.mTiming};
                }();
                strike.mPowerPhase = frame.mPhase;
                strike.mOrdinaryPhase = ESM4::OrdinaryMeleePhase::Start;
                strike.mSequenceTiming = frame.mTiming;
                strike.mRetirement = frame.mRetirement; strike.mInactive = frame.mInactive;
            }
            else
            {
                if (!source.mOrdinaryKeys) throw std::invalid_argument("native ordinary strike has no phase keys");
                const auto frame = ESM4::advanceOrdinaryMeleeFrame({previousClock,
                    strike.mOrdinaryPhase, *strike.mSequenceTiming}, duration, strike.mPlaybackSpeed,
                    source.mFrequency, source.mBegin, source.mEnd, *source.mOrdinaryKeys, freezeClock,
                    strike.mPoseSnapshot ? std::optional(strike.mPoseSnapshot->mDestinationFrame) : std::nullopt);
                strike.mOrdinaryPhase = frame.mPhase;
                strike.mSequenceTiming = frame.mTiming;
            }
            if (!strike.mSequenceTiming->mEasing) strike.mPoseSnapshot.reset();
            const float target = source.rendererTime(strike.mSequenceTiming->mOutputTime);
            if (target < strike.mAnimationTime) throw std::invalid_argument("native owned strike renderer rewind");
            strike.mAnimationTime = target;
        };
        // Paired strikes use the same duration and distinct histories. The
        // body remains the only process/contact phase authority.
        if (next.mFirstPerson && next.mFirstPerson->mStrike)
            updateStrike(*next.mFirstPerson->mStrike, state->mFirstPerson->mClock, true);
        if (next.mStrike && ((next.mFirstPerson && next.mFirstPerson->mStrike)
                || next.mStrike->mKind == ESM4::MeleeStrikeKind::Counter))
            updateStrike(*next.mStrike, clock->second, false);
        const auto updateRetirement = [&](ESM4::MeleeSequenceTiming& timing, float& animationTime,
                                          ESM4::RuntimeReactionRetirement& retirement,
                                          const OblivionMeleeSequenceMetadata& source, float viewClock,
                                          std::optional<float> destination = std::nullopt) {
            if (!retirement.mStartClock) retirement.mStartClock = viewClock;
            const float end = *retirement.mStartClock + retirement.mDuration;
            if (!std::isfinite(end)) throw std::invalid_argument("overflowing native melee retirement clock");
            if (viewClock >= end) return false;
            // State3 retains its absolute retirement start/end rather than
            // state1's previous-output assignment to the same native fields.
            auto manager = timing;
            manager.mEasing = true;
            manager.mEaseStart = retirement.mStartClock;
            manager.mEaseEnd = end;
            timing = ESM4::updateMeleeSequenceTiming(manager, viewClock,
                source.mFrequency, source.mBegin, source.mEnd, destination, source.mCycle);
            timing.mEasing = false;
            const float target = source.rendererTime(timing.mOutputTime);
            if (target < animationTime && source.mCycle != ESM4::MeleeSequenceCycle::Loop)
                throw std::invalid_argument("native retiring sequence renderer rewind");
            animationTime = target;
            return true;
        };
        const auto updateReaction = [&](ESM4::RuntimeMeleeReaction& reaction, float viewClock, bool firstPerson) {
            if (!firstPerson && values->mProcessAction != reaction.processAction())
                throw std::invalid_argument("mismatched native melee reaction action");
            const auto& source = sourceFor(reaction.mAnimationGroup, firstPerson);
            if (!source.mReactionKeys) throw std::invalid_argument("native reaction has no Start/End keys");
            const auto nextSequence = ESM4::advanceNativeClampSequence(
                {reaction.mStarted, reaction.mSequenceTiming, reaction.mRetirement, reaction.mInactive},
                viewClock, source.mFrequency, source.mBegin, source.mEnd, *source.mReactionKeys,
                source.mRetirementDuration, freezeClock,
                reaction.mPoseSnapshot ? std::optional(reaction.mPoseSnapshot->mDestinationFrame) : std::nullopt);
            reaction.mStarted = nextSequence.mStarted;
            reaction.mSequenceTiming = nextSequence.mTiming;
            reaction.mRetirement = nextSequence.mRetirement;
            reaction.mInactive = nextSequence.mInactive;
            if (!reaction.mInactive)
            {
                if (!reaction.mSequenceTiming.mEasing) reaction.mPoseSnapshot.reset();
                const float target = source.rendererTime(reaction.mSequenceTiming.mOutputTime);
                if (target < reaction.mAnimationTime) throw std::invalid_argument("native reaction renderer rewind");
                reaction.mAnimationTime = target;
            }
        };
        if (next.mReaction && !next.mReaction->mInactive)
            updateReaction(*next.mReaction, nextClock, false);
        if (next.mFirstPerson && next.mFirstPerson->mReaction && !next.mFirstPerson->mReaction->mInactive)
            updateReaction(*next.mFirstPerson->mReaction, next.mFirstPerson->mClock, true);
        const auto updatePassive = [&](auto& passive, auto& retiring, float viewClock, bool first) {
            if (!passive) return;
            const bool detached = std::visit([&](auto& sequence) {
                const auto& source = sourceFor(sequence.mAnimationGroup, first);
                ESM4::MeleeSequenceTiming* timing;
                bool retire = false;
                std::optional<ESM4::RuntimeReactionRetirement> retirement;
                if constexpr (std::is_same_v<std::decay_t<decltype(sequence)>, ESM4::RuntimeMeleeReaction>)
                {
                    if (sequence.mInactive) return true;
                    timing = &sequence.mSequenceTiming;
                    retirement = sequence.mRetirement;
                    if (!source.mReactionKeys)
                        throw std::invalid_argument("native passive reaction has no Start/End keys");
                    if (!retirement && !freezeClock && !timing->mEasing && timing->mOffset)
                    {
                        const auto progress = ESM4::advanceReactionSlot(
                            sequence.mStarted, *timing->mOffset, viewClock, *source.mReactionKeys);
                        sequence.mStarted = progress.mStarted;
                        retire = progress.mRetire;
                    }
                }
                else
                {
                    if (!sequence.mSequenceTiming)
                        throw std::invalid_argument("native passive strike has no timing");
                    timing = &*sequence.mSequenceTiming;
                    const bool power = sequence.mKind >= ESM4::MeleeStrikeKind::StandingPower;
                    if (power ? !source.mPowerKeys : !source.mOrdinaryKeys)
                        throw std::invalid_argument("native passive strike has no phase keys");
                    // AnimData advances every resident slot independently of
                    // process action. This visual phase never dispatches a hit.
                    if (power)
                        (void)ESM4::advancePowerMeleePhase(
                            sequence.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start), 0, 0, *source.mPowerKeys);
                    else
                        (void)ESM4::advanceOrdinaryMeleePhase(sequence.mOrdinaryPhase, 0, 0, *source.mOrdinaryKeys);
                    if (!freezeClock && !timing->mEasing && timing->mOffset)
                    {
                        if (sequence.mKind != ESM4::MeleeStrikeKind::Counter)
                            timing->mOffset = ESM4::correctMeleeSequenceOffset(
                                *timing->mOffset, source.mBegin, sequence.mPlaybackSpeed, duration);
                        if (power)
                            sequence.mPowerPhase = ESM4::advancePowerMeleePhase(
                                sequence.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start),
                                *timing->mOffset, viewClock, *source.mPowerKeys);
                        else
                            sequence.mOrdinaryPhase = ESM4::advanceOrdinaryMeleePhase(
                                sequence.mOrdinaryPhase, *timing->mOffset, viewClock, *source.mOrdinaryKeys);
                        const float end = power ? source.mPowerKeys->back() : source.mOrdinaryKeys->back();
                        retire = ESM4::advanceReactionSlot(true, *timing->mOffset, viewClock, {0, end}).mRetire;
                    }
                }
                // Release the action slot at End so the next action can start.
                if (retire || retirement)
                {
                    if (!retirement && source.mRetirementDuration > 0)
                        retirement = ESM4::RuntimeReactionRetirement{source.mRetirementDuration, {}};
                    if (retirement)
                        retiring.push_back(ESM4::RuntimeRetiringMeleeSequence{passive->cause(),
                            sequence.mAnimationGroup, sequence.mAnimationTime, *timing, *retirement});
                    return true;
                }
                *timing = ESM4::updateMeleeSequenceTiming(*timing, viewClock,
                    source.mFrequency, source.mBegin, source.mEnd,
                    sequence.mPoseSnapshot ? std::optional(sequence.mPoseSnapshot->mDestinationFrame) : std::nullopt);
                if (!timing->mEasing) sequence.mPoseSnapshot.reset();
                const float target = source.rendererTime(timing->mOutputTime);
                if (target < sequence.mAnimationTime)
                    throw std::invalid_argument("native passive sequence renderer rewind");
                sequence.mAnimationTime = target;
                return false;
            }, passive->mSequence);
            if (detached) passive.reset();
        };
        updatePassive(next.mPassiveSequence, next.mRetiringSequences, nextClock, false);
        if (next.mFirstPerson)
            updatePassive(next.mFirstPerson->mPassiveSequence, next.mFirstPerson->mRetiringSequences,
                next.mFirstPerson->mClock, true);
        auto retained = next.mRetiringSequences.begin();
        for (auto current = next.mRetiringSequences.begin(); current != next.mRetiringSequences.end(); ++current)
            if (updateRetirement(current->mSequenceTiming, current->mAnimationTime,
                    current->mRetirement, sourceFor(current->mAnimationGroup), nextClock))
            {
                if (retained != current) *retained = std::move(*current);
                ++retained;
            }
        next.mRetiringSequences.erase(retained, next.mRetiringSequences.end());
        if (next.mFirstPerson)
        {
            auto& sequences = next.mFirstPerson->mRetiringSequences;
            auto retained = sequences.begin();
            for (auto current = sequences.begin(); current != sequences.end(); ++current)
                if (updateRetirement(current->mSequenceTiming, current->mAnimationTime,
                        current->mRetirement, sourceFor(current->mAnimationGroup, true), next.mFirstPerson->mClock))
                {
                    if (retained != current) *retained = std::move(*current);
                    ++retained;
                }
            sequences.erase(retained, sequences.end());
        }
        const auto updateHeld = [&](auto& view, float viewClock, bool first) {
            for (auto& held : view.mHeldBlocks)
            {
                if (held.mInactive) continue;
                const OblivionMeleeSequenceMetadata* matched = nullptr;
                for (const auto& source : metadata)
                    if (source.mFirstPerson == first && Misc::StringUtils::ciEqual(source.mGroup, held.mAnimationGroup))
                    {
                        if (matched) throw std::invalid_argument("ambiguous native held-block frame source");
                        matched = &source;
                    }
                if (!matched || matched->mCycle != ESM4::MeleeSequenceCycle::Loop)
                    throw std::invalid_argument("native held-block frame requires its cyclic source");
                const auto& source = *matched;
                if (held.mRetirement)
                {
                    // NI initializes offset before testing state3 expiry.
                    if (!held.mSequenceTiming.mOffset)
                        held.mSequenceTiming.mOffset = ESM4::initialMeleeSequenceOffset(viewClock);
                    if (!updateRetirement(held.mSequenceTiming, held.mAnimationTime,
                            *held.mRetirement, source, viewClock,
                            held.mPoseSnapshot ? std::optional(held.mPoseSnapshot->mDestinationFrame) : std::nullopt))
                    {
                        held.mSequenceTiming.mEaseStart = held.mRetirement->mStartClock;
                        held.mSequenceTiming.mEaseEnd = static_cast<float>(
                            double(*held.mRetirement->mStartClock) + held.mRetirement->mDuration);
                        deactivateHeldBlockTiming(held.mSequenceTiming, source.mFrequency);
                        held.mInactive = true;
                        held.mPoseSnapshot.reset();
                    }
                }
                else
                {
                    held.mSequenceTiming = ESM4::updateMeleeSequenceTiming(held.mSequenceTiming,
                        viewClock, source.mFrequency, source.mBegin, source.mEnd,
                        held.mPoseSnapshot ? std::optional(held.mPoseSnapshot->mDestinationFrame) : std::nullopt,
                        ESM4::MeleeSequenceCycle::Loop);
                    if (!held.mSequenceTiming.mEasing) held.mPoseSnapshot.reset();
                    held.mAnimationTime = source.rendererTime(held.mSequenceTiming.mOutputTime);
                }
            }
        };
        updateHeld(next, nextClock, false);
        if (next.mFirstPerson) updateHeld(*next.mFirstPerson, next.mFirstPerson->mClock, true);
        if (next.mDodge)
        {
            const auto advance = [&](ESM4::RuntimeDodgeView& view, bool first) {
                const auto& source = sourceFor(view.mGroup, first);
                const double time = double(view.mTime) + (freezeClock ? 0.0 : double(duration) * view.mRate);
                if (!std::isfinite(time) || source.mFrequency <= 0)
                    throw std::invalid_argument("invalid blocking dodge frame");
                view.mTime = static_cast<float>(std::min(time, double(view.mEnd)));
            };
            advance(next.mDodge->mBody, false);
            if (next.mDodge->mFirstPerson) advance(*next.mDodge->mFirstPerson, true);
        }
        next.validate();
        auto data = std::make_unique<PreparedMeleeReactionFrame::Data>();
        if (!mPreparedReleaseIdentity.mValue) mPreparedReleaseIdentity.mValue = std::make_shared<const char>();
        data->mOwner = this; data->mIdentity = mPreparedReleaseIdentity.mValue;
        data->mActor = actor; data->mValues = *values; data->mLife = *life;
        data->mExpected = *state; data->mNext = std::move(next);
        data->mClock = clock->second; data->mNextClock = nextClock;
        return std::unique_ptr<PreparedMeleeReactionFrame>(new PreparedMeleeReactionFrame(std::move(data)));
    }

    bool OblivionCombatService::commitMeleeReactionFrame(PreparedMeleeReactionFrame& frame) noexcept
    {
        if (!frame.isValid() || frame.mData->mOwner != this) return false;
        auto& data = *frame.mData;
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        std::swap(mMeleeStates.find(data.mActor)->second, data.mNext);
        mAnimationClocks.find(data.mActor)->second = data.mNextClock;
        data.mCommitted = true;
        return true;
    }

    bool OblivionCombatService::recoverInactiveMeleeReaction(const ESM::FormKey& actor, bool blockIdlePresent)
    {
        const auto found = mMeleeStates.find(actor);
        const auto values = mActorValues.find(actor);
        if (found == mMeleeStates.end() || values == mActorValues.end()
            || values->second.mProcess != ESM4::ActorValueProcess::Active) return false;
        if (found->second.mFirstPerson && found->second.mFirstPerson->mReaction
            && found->second.mFirstPerson->mReaction->mInactive)
        {
            Log(Debug::Verbose) << "M15 first-person reaction recovered: actor=" << actor.serialize()
                                << " cause=" << found->second.mFirstPerson->mReaction->mContactId;
            found->second.mFirstPerson->mReaction.reset();
        }
        if (!found->second.mReaction || !found->second.mReaction->mInactive
            || values->second.mProcessAction != found->second.mReaction->processAction()) return false;
        const bool keepBlock = found->second.mReaction->mKind == ESM4::MeleeReactionKind::BlockHit && blockIdlePresent;
        values->second.mProcessAction = keepBlock ? ESM4::ProcessAction::Block : ESM4::ProcessAction::Idle;
        found->second.mReaction.reset();
        found->second.mInput = {};
        return true;
    }

    void OblivionCombatService::clearMeleeVisualHistory(const ESM::FormKey& actor) noexcept
    {
        endBlockingDodge(actor);
        const auto found = mMeleeStates.find(actor);
        if (found != mMeleeStates.end())
        {
            found->second.mRetiringSequences.clear();
            found->second.mPassiveSequence.reset();
            if (found->second.mFirstPerson)
            {
                found->second.mFirstPerson->mRetiringSequences.clear();
                found->second.mFirstPerson->mPassiveSequence.reset();
            }
        }
    }

    bool OblivionCombatService::finishMeleeStrike(std::uint64_t id, const ESM::FormKey& actor, bool blockIdlePresent)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mStrike || found->second.mStrike->mActionId != id)
            return false;
        if (found->second.mStrike->mKind == ESM4::MeleeStrikeKind::Counter && !found->second.mStrike->mInactive)
            return false;
        const bool keepBlocking = blockIdlePresent && found->second.mStrike->mKind == ESM4::MeleeStrikeKind::Counter
            && found->second.mStrike->mContactCommitted && getProcessAction(actor) == ESM4::ProcessAction::Block;
        if (isActionPending(id, actor))
            consumeContactAction(id, actor);
        clearMeleePlaybackAction(actor);
        if (keepBlocking) mActorValues.find(actor)->second.mProcessAction = ESM4::ProcessAction::Block;
        found->second.mStrike.reset();
        finishFirstPersonMeleeStrike(actor);
        return true;
    }

    bool OblivionCombatService::finishFirstPersonMeleeStrike(const ESM::FormKey& actor)
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mFirstPerson || !found->second.mFirstPerson->mStrike)
            return false;
        const auto& strike = *found->second.mFirstPerson->mStrike;
        if (strike.mKind == ESM4::MeleeStrikeKind::Counter ? !strike.mInactive
                : strike.mKind >= ESM4::MeleeStrikeKind::StandingPower
                    ? strike.mPowerPhase != ESM4::PowerMeleePhase::End
                    : strike.mOrdinaryPhase != ESM4::OrdinaryMeleePhase::End)
            return false;
        // Keep the finished view's causal history until the body releases the
        // same action. It contributes no pose and receives no manager updates.
        if (found->second.mStrike) return false;
        Log(Debug::Verbose) << "M15 first-person strike recovered: actor=" << actor.serialize()
                            << " id=" << strike.mActionId;
        found->second.mFirstPerson->mStrike.reset();
        return true;
    }

    OblivionPhysicalConditionChange captureOblivionPhysicalConditionChange(
        const MWWorld::Ptr& owner, const MWWorld::Ptr& item, float condition)
    {
        if (item.isEmpty() || !std::isfinite(condition) || condition < 0)
            throw std::invalid_argument("invalid native physical condition candidate");
        const auto& ref = item.getCellRef();
        const auto native = ref.getNativeItemCondition();
        if ((ref.getNativeItemScale() && !std::isfinite(*ref.getNativeItemScale()))
            || (native && (!std::isfinite(*native) || *native < 0)))
            throw std::invalid_argument("invalid native physical condition snapshot");
        return {owner, item, native, ref.getCharge(), ref.getChargeIntRemainder(), ref.getCount(), condition,
            ref.getNativeItemScale()};
    }

    OblivionPhysicalEnchantmentChargeChange captureOblivionPhysicalEnchantmentChargeChange(
        const MWWorld::Ptr& owner, const MWWorld::Ptr& item, float charge)
    {
        if (item.isEmpty() || !std::isfinite(charge) || charge < 0)
            throw std::invalid_argument("invalid native enchantment charge publication");
        const float current = item.getCellRef().getEnchantmentCharge();
        if (!std::isfinite(current) || (current < 0 && current != -1))
            throw std::invalid_argument("invalid native enchantment charge snapshot");
        return {owner, item, current, charge};
    }

    OblivionCombatRandomTransition OblivionCombatService::prepareCombatRandom(unsigned draws) const
    {
        if (draws == 0 || draws > MaxPhysicalContactRandomDraws)
            throw std::invalid_argument("invalid native physical contact random draw count");
        std::uint32_t next = mCombatRngState;
        for (unsigned i = 0; i < draws; ++i)
            next = ESM4::combatRandomDraw(next).mNextState;
        return {mCombatRngState, next, draws};
    }

    std::uint16_t OblivionCombatService::drawNativeRandom() noexcept
    {
        const auto draw = ESM4::combatRandomDraw(mCombatRngState);
        mCombatRngState = draw.mNextState;
        return draw.mValue;
    }

    struct OblivionCombatService::PreparedPhysicalContact::Impl
    {
        struct Gear
        {
            MWWorld::Ptr mItem;
            std::weak_ptr<const char> mIdentity;
            ESM::RefId mBase;
            std::optional<float> mCondition;
            int mCount, mCharge;
            float mRemainder;
            std::uint32_t mEnchantment;
            std::optional<float> mExtraScale;
            ESM::FormKey mPoison{};
        };
        struct Participant
        {
            MWWorld::Ptr mActor;
            std::weak_ptr<const char> mIdentity, mStorageIdentity;
            MWWorld::InventoryStore* mInventory = nullptr;
            CreatureStats* mStats = nullptr;
            DrawState mDraw;
            ESM::Position mPosition;
            ESM::FormKey mPlacedBase;
            float mScale;
            ESM4::RuntimeActorValues mValues;
            ESM4::RuntimeActorLife mLife;
            std::optional<ESM4::RuntimeActorBaseOverride> mBase;
            std::optional<ESM4::RuntimeMeleeState> mMelee;
            std::optional<ESM4::RuntimeBowState> mBow;
            std::optional<float> mClock;
            std::array<std::optional<Gear>, MWWorld::InventoryStore::Slots> mSlots;

            void capture(OblivionCombatService& owner, const MWWorld::Ptr& actor, const ESM::FormKey& key)
            {
                mActor = actor;
                mValues = *owner.findActorValues(key);
                mLife = *owner.findActorLife(key);
                if (const auto* value = owner.findActorBase(mValues.mBase)) mBase = *value;
                if (const auto* value = owner.findMeleeState(key)) mMelee = *value;
                if (const auto* value = owner.findBowState(key)) mBow = *value;
                if (const auto clock = owner.mAnimationClocks.find(key); clock != owner.mAnimationClocks.end())
                    mClock = clock->second;
                mStats = &actor.getClass().getCreatureStats(actor);
                mDraw = mStats->getDrawState();
                if (actor.getClass().hasInventoryStore(actor))
                {
                    mInventory = &actor.getClass().getInventoryStore(actor);
                    mStorageIdentity = mInventory->prepareStorageIdentity();
                    for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
                        if (const auto item = mInventory->getSlot(slot); item != mInventory->end())
                        {
                            const auto& ref = item->getCellRef();
                            if (ref.getNativeItemScale() && !std::isfinite(*ref.getNativeItemScale()))
                                throw std::invalid_argument("Invalid equipped ExtraScale snapshot");
                            mSlots[slot] = Gear{*item, item->getRefData().prepareRuntimeIdentity(), ref.getRefId(),
                                ref.getNativeItemCondition(), ref.getCount(), ref.getCharge(), ref.getChargeIntRemainder(),
                                std::bit_cast<std::uint32_t>(ref.getEnchantmentCharge()), ref.getNativeItemScale(),
                                ref.getNativeWeaponPoison()};
                        }
                }
                mPosition = actor.getRefData().getPosition();
                if (const auto* ref = actor.getCellRef().getNativeActor()) mPlacedBase = ref->mBaseKey;
                else if (const auto* reference = actor.getCellRef().getNativeReference()) mPlacedBase = reference->mBaseKey;
                mScale = actor.getCellRef().getScale();
                // Obtain the lease after class access has initialized custom data.
                mIdentity = actor.getRefData().prepareRuntimeIdentity();
            }

            bool valid(const OblivionCombatService& owner) const noexcept
            {
                if (mIdentity.expired() || (mInventory && mStorageIdentity.expired())) return false;
                const auto same = [](const auto* value, const auto& expected) {
                    return bool(value) == expected.has_value() && (!value || *value == *expected);
                };
                const auto* values = owner.findActorValues(mValues.mActor);
                const auto* life = owner.findActorLife(mValues.mActor);
                const auto* melee = owner.findMeleeState(mValues.mActor);
                const auto clock = owner.mAnimationClocks.find(mValues.mActor);
                if (!values || *values != mValues || !life || *life != mLife
                    || !same(owner.findActorBase(mValues.mBase), mBase)
                    || !same(melee, mMelee)
                    || !same(owner.findBowState(mValues.mActor), mBow)
                    || (clock != owner.mAnimationClocks.end()) != mClock.has_value()
                    || (mClock && std::bit_cast<std::uint32_t>(clock->second)
                        != std::bit_cast<std::uint32_t>(*mClock)) || mStats->getDrawState() != mDraw
                    || mActor.getCellRef().getScale() != mScale)
                    return false;
                // Structural equality above checks optional ownership; clock
                // leases also preserve the zero sign stored in the save wire.
                if (melee && melee->mFirstPerson
                    && std::bit_cast<std::uint32_t>(melee->mFirstPerson->mClock)
                        != std::bit_cast<std::uint32_t>(mMelee->mFirstPerson->mClock))
                    return false;
                const auto& position = mActor.getRefData().getPosition();
                for (unsigned i = 0; i < 3; ++i)
                    if (position.pos[i] != mPosition.pos[i] || position.rot[i] != mPosition.rot[i]) return false;
                if (mValues.mOwner == ESM4::ActorValueOwner::NonPlayer)
                {
                    if (const auto* ref = mActor.getCellRef().getNativeActor())
                    {
                        if (ref->mFormKey != mValues.mActor || ref->mBaseKey != mPlacedBase) return false;
                    }
                    else if (const auto* reference = mActor.getCellRef().getNativeReference())
                    {
                        if (reference->mFormKey != mValues.mActor || reference->mBaseKey != mPlacedBase) return false;
                    }
                    else return false;
                }
                if (mInventory)
                    for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
                    {
                        const auto item = mInventory->getSlot(slot);
                        const auto& expected = mSlots[slot];
                        if ((item != mInventory->end()) != expected.has_value()) return false;
                        if (!expected) continue;
                        if (expected->mIdentity.expired() || *item != expected->mItem) return false;
                        const auto& ref = item->getCellRef();
                        if (ref.getNativeWeaponPoison() != expected->mPoison
                            || ref.getRefId() != expected->mBase || ref.getCount() != expected->mCount
                            || ref.getNativeItemCondition() != expected->mCondition || ref.getCharge() != expected->mCharge
                            || !ref.hasNativeItemScale(expected->mExtraScale)
                            || ref.getChargeIntRemainder() != expected->mRemainder
                            || std::bit_cast<std::uint32_t>(ref.getEnchantmentCharge()) != expected->mEnchantment)
                            return false;
                    }
                return true;
            }
        };
        struct Condition
        {
            MWWorld::Ptr mItem;
            MWWorld::CellRef mReference;
            bool mApply;
            OblivionWeaponBreakDisposition mBreakDisposition;
            bool mApplyEnchantmentCharge = false;
            bool mApplyPoison = false;
            ESM::FormKey mPoison{};
        };
        OblivionCombatService* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mId = 0;
        Participant mAttacker;
        std::optional<Participant> mVictim;
        std::vector<std::pair<std::uint64_t, ESM::FormKey>> mOwnedActions;
        ESM4::RuntimeActorValues mAttacking;
        std::optional<ESM4::RuntimeActorValues> mReceiving;
        std::optional<ESM4::RuntimeActorLife> mReceivingLife;
        std::optional<PreparedLifeTransition> mTransition, mExpectedTransition;
        std::uint64_t mExpectedNextDeath = 0;
        std::optional<decltype(OblivionCombatService::mActorKnockback)> mKnockback;
        std::optional<ESM4::TimedKnockbackState> mExpectedKnockback;
        std::optional<decltype(OblivionCombatService::mGetUpPlayback)> mPhysicalHitGraph;
        std::optional<ESM4::RuntimeGetUpPlayback> mExpectedPhysicalHitGraph;
        std::optional<OblivionCombatRandomTransition> mRandom;
        std::optional<float> mPlayerTimer;
        std::unique_ptr<OblivionActorProjection> mPlayerView;
        std::unique_ptr<PreparedNonPlayerView> mAttackerView, mVictimView;
        std::vector<Condition> mConditions;
        std::map<ESM::FormKey, ESM4::RuntimeMeleeState> mReactionStates;
        std::map<ESM::FormKey, float> mReactionClocks;
        std::vector<std::uint64_t> mReactionCanceledActions;
        struct CounterAllocation
        {
            ESM4::ActionLedger mExpected, mNext;
            decltype(OblivionCombatService::mActionOwners) mExpectedOwners, mNextOwners;
        };
        std::optional<CounterAllocation> mCounterAllocation;
        struct Unequip
        {
            MWWorld::Ptr mItem;
            MWWorld::InventoryStore* mInventory;
            std::unique_ptr<MWWorld::InventoryStore::PreparedUnequip> mPreparation;
        };
        std::vector<Unequip> mUnequips;
        // All continuations prepared from this contact compete for one right.
        std::shared_ptr<bool> mContinuation = std::make_shared<bool>(false);
        std::weak_ptr<const char> mFrameIdentity;
        std::shared_ptr<bool> mPreSpeechMastery = std::make_shared<bool>(false);
        bool mCanPreparePreSpeechParalysis = false;
        bool mCanPreparePreSpeechPhysicalHit = false;
        bool mIsPreSpeechMastery = false;
        bool mRequestsMastery = false;
        bool mIsContinuation = false;
        bool mCanContinue = false;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedPhysicalContact::PreparedPhysicalContact(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedPhysicalContact::~PreparedPhysicalContact() = default;
    OblivionCombatService::PreparedPhysicalContact::PreparedPhysicalContact(PreparedPhysicalContact&&) noexcept = default;
    OblivionCombatService::PreparedPhysicalContact& OblivionCombatService::PreparedPhysicalContact::operator=(
        PreparedPhysicalContact&&) noexcept = default;

    bool OblivionCombatService::PreparedPhysicalContact::isValid() const noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->validatePhysicalContact(*this);
    }

    bool OblivionCombatService::PreparedPhysicalContact::commit() noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->commitPhysicalContact(*this);
    }

    bool OblivionCombatService::PreparedPhysicalContact::victimRemainsAlive() const noexcept
    {
        return mImpl && mImpl->mReceivingLife && mImpl->mReceivingLife->mPhase == ESM4::ActorLifePhase::Alive;
    }

    std::optional<OblivionCombatService::PreparedPhysicalContact::VictimHitValues>
    OblivionCombatService::PreparedPhysicalContact::victimHitValues() const
    {
        if (!isValid() || !mImpl->mReceiving) return std::nullopt;
        const auto& values = *mImpl->mReceiving;
        const bool player = values.mOwner == ESM4::ActorValueOwner::Player;
        const auto* base = player ? nullptr : mImpl->mOwner->findActorBase(values.mBase);
        const auto integer = [&](std::uint8_t av) {
            return player ? ESM4::composeIntegerActorValue(ESM4::combatBaseValue(values.mValues[av].mBase),
                values.mValues[av].mModifiers, values.mOwner, values.mProcess)
                          : nonPlayerInteger(values, av, base);
        };
        const float fatigue = player
            ? ESM4::composeActorValue(values.mValues[ESM4::AV::Fatigue], values.mOwner, values.mProcess)
            : nonPlayerFloat(values, ESM4::AV::Fatigue, base);
        return VictimHitValues{ integer(ESM4::AV::Health), integer(ESM4::AV::Fatigue), integer(ESM4::AV::Agility),
            integer(ESM4::AV::Luck),
            ESM4::combatFatigueRatio(fatigue, ESM4::combatBaseValue(values.mValues[ESM4::AV::Fatigue].mBase)) };
    }

    std::optional<float> OblivionCombatService::PreparedPhysicalContact::resourceActorValue(
        const MWWorld::Ptr& actor, std::uint8_t value) const
    {
        if (!isValid() || actor.isEmpty() || (value != ESM4::AV::Health && value != ESM4::AV::Fatigue))
            return std::nullopt;
        const ESM4::RuntimeActorValues* values = nullptr;
        if (actor == mImpl->mAttacker.mActor)
            values = &mImpl->mAttacking;
        else if (mImpl->mVictim && actor == mImpl->mVictim->mActor && mImpl->mReceiving)
            values = &*mImpl->mReceiving;
        if (!values || !actor.getRefData().isEnabled())
            return std::nullopt;
        return values->mOwner == ESM4::ActorValueOwner::Player
            ? ESM4::composeActorValue(values->mValues[value], values->mOwner, values->mProcess)
            : nonPlayerFloat(*values, value, mImpl->mOwner->findActorBase(values->mBase));
    }

    bool OblivionCombatService::PreparedPhysicalContact::continuationAvailable() const noexcept
    {
        return mImpl && mImpl->mCommitted && mImpl->mCanContinue && !*mImpl->mContinuation
            && !mImpl->mIdentity.expired() && !mImpl->mFrameIdentity.expired()
            && !mImpl->mAttacker.mIdentity.expired()
            && mImpl->mVictim && !mImpl->mVictim->mIdentity.expired();
    }

    std::unique_ptr<OblivionCombatService::PreparedPhysicalContact>
    OblivionCombatService::PreparedPhysicalContact::prepareContinuation(
        const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode)
    {
        if (!continuationAvailable() || (deltas.mVictimDefaultParalysisPower && *mImpl->mPreSpeechMastery))
            return nullptr;
        // This is a capability carried by the committed contact, not a general
        // permission to publish more effects for an arbitrary consumed ID.
        if (deltas.mAttackerFatigue != 0 || deltas.mVictimHealth != 0 || deltas.mVictimMagicka != 0 || deltas.mVictimFatigue != 0
            || deltas.mVictimBlockFatigue != 0 || !deltas.mConditionChanges.empty()
            || deltas.mVictimDisease || deltas.mMeleeEnchantmentEffects || deltas.mWeaponAbsorb
            || deltas.mPoisonUse || !deltas.mEnchantmentChargeChanges.empty()
            || (deltas.mKnockback && mImpl->mKnockback) || deltas.mOrdinaryHitArguments
            || deltas.mVictimPhysicalHit)
            throw std::invalid_argument("native contact continuation cannot repeat damage, wear or knockback");
        auto prepared = mImpl->mOwner->preparePhysicalContactImpl(mImpl->mId,
            mImpl->mAttacker.mActor, mImpl->mVictim->mActor, deltas, player, false, {},
            playerBase, playerGodMode, mImpl->mContinuation);
        if (prepared) prepared->mImpl->mPreSpeechMastery = mImpl->mPreSpeechMastery;
        return prepared;
    }

    bool OblivionCombatService::PreparedPhysicalContact::preSpeechParalysisAvailable() const noexcept
    {
        return continuationAvailable() && mImpl->mCanPreparePreSpeechParalysis && !*mImpl->mPreSpeechMastery;
    }

    std::unique_ptr<OblivionCombatService::PreparedPhysicalContact>
    OblivionCombatService::PreparedPhysicalContact::preparePreSpeechParalysis(float casterPower,
        MWWorld::Player* player, const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode)
    {
        if (!preSpeechParalysisAvailable()) return nullptr;
        OblivionPhysicalContactDeltas effect;
        effect.mVictimDefaultParalysisPower = casterPower;
        auto prepared = prepareContinuation(effect, player, playerBase, playerGodMode);
        if (prepared)
        {
            prepared->mImpl->mIsPreSpeechMastery = true;
            prepared->mImpl->mPreSpeechMastery = mImpl->mPreSpeechMastery;
        }
        return prepared;
    }

    bool OblivionCombatService::PreparedPhysicalContact::preSpeechPhysicalHitAvailable() const noexcept
    {
        return continuationAvailable() && mImpl->mCanPreparePreSpeechPhysicalHit && !*mImpl->mPreSpeechMastery;
    }

    std::unique_ptr<OblivionCombatService::PreparedPhysicalContact>
    OblivionCombatService::PreparedPhysicalContact::preparePreSpeechPhysicalHit(
        const std::array<float, 3>& sourcePosition, float force, float startedHour,
        MWWorld::Player* player, const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode)
    {
        if (!preSpeechPhysicalHitAvailable()) return nullptr;
        OblivionPhysicalContactDeltas effect;
        effect.mVictimPhysicalHit = ESM4::RuntimePhysicalHit{mImpl->mId, sourcePosition, force, startedHour, false};
        auto prepared = mImpl->mOwner->preparePhysicalContactImpl(mImpl->mId,
            mImpl->mAttacker.mActor, mImpl->mVictim->mActor, effect, player, false, {},
            playerBase, playerGodMode, mImpl->mContinuation, true);
        if (prepared)
        {
            prepared->mImpl->mIsPreSpeechMastery = true;
            prepared->mImpl->mPreSpeechMastery = mImpl->mPreSpeechMastery;
        }
        return prepared;
    }

    void OblivionCombatService::PreparedPhysicalContact::notifyEquipmentChange(const MWWorld::Ptr& item)
    {
        if (!mImpl || !mImpl->mCommitted || mImpl->mIdentity.expired()) return;
        for (auto& unequip : mImpl->mUnequips)
            if (unequip.mItem == item) unequip.mPreparation->notify();
    }

    std::unique_ptr<OblivionCombatService::PreparedPhysicalContact>
    OblivionCombatService::preparePhysicalContact(std::uint64_t id,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
        bool victimEssential, const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode)
    {
        return preparePhysicalContactImpl(id, attacker, victim, deltas, player, victimEssential,
            recovery, playerBase, playerGodMode, {});
    }

    std::unique_ptr<OblivionCombatService::PreparedPhysicalContact>
    OblivionCombatService::preparePhysicalContactImpl(std::uint64_t id,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
        bool victimEssential, const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode,
        std::shared_ptr<bool> continuation, bool physicalHitPhase)
    {
        const auto actorKey = [&](const MWWorld::Ptr& ptr) {
            if (ptr.isEmpty())
                throw std::invalid_argument("native physical contact has no attacker");
            return player && ptr == player->getPlayer()
                ? ESM::FormKey::dynamic("player", 1) : ptr.getCellRef().getFormKey();
        };
        const auto attackerKey = actorKey(attacker);
        if (deltas.mVictimPhysicalHit)
        {
            deltas.mVictimPhysicalHit->validate();
            if (!physicalHitPhase || !continuation || deltas.mVictimPhysicalHit->mCauseAction != id
                || deltas.mVictimPhysicalHit->mApplied || deltas.mVictimDefaultParalysisPower)
                throw std::invalid_argument("physical hit requires its committed pre-speech contact phase");
        }
        if (deltas.mVictimDefaultParalysisPower && !continuation)
            throw std::invalid_argument("native default paralysis requires a committed contact continuation");
        if (continuation ? (*continuation || !isActionConsumed(id)) : !isActionPending(id, attackerKey))
            return nullptr;
        // A draw ID belongs to the release transaction, never a melee contact
        // or an in-flight impact. Reject before resource/RNG preparation.
        if (const auto* bow = findBowState(attackerKey); bow && bow->mActionId == id)
            return nullptr;
        const auto validateActor = [&](const MWWorld::Ptr& ptr, const ESM::FormKey& key) {
            const auto* values = findActorValues(key);
            const auto* life = findActorLife(key);
            if (!values || !life || life->mBase != values->mBase)
                throw std::invalid_argument("native physical contact requires matching values and lifecycle");
            if (values->mOwner == ESM4::ActorValueOwner::Player)
            {
                validatePlayerIdentity(*values);
                if (!player || ptr != player->getPlayer())
                    throw std::invalid_argument("native physical contact Player binding mismatch");
            }
            else
                validateNonPlayerIdentity(ptr, *values);
            return values;
        };
        if (const auto* melee = findMeleeState(attackerKey); !continuation && melee && melee->mAiIntent && melee->mStrike
            && melee->mStrike->mKind != ESM4::MeleeStrikeKind::Counter
            && melee->mStrike->mActionId == id && !victim.isEmpty()
            && actorKey(victim) != melee->mAiIntent->mTarget)
            throw std::invalid_argument("native melee AI contact does not match its owned target");
        if (const auto* melee = findMeleeState(attackerKey); melee && melee->mStrike
            && melee->mStrike->mActionId == id && melee->mStrike->mKind == ESM4::MeleeStrikeKind::Counter)
        {
            if (!isMeleeContactPending(id, attackerKey)
                || getProcessAction(attackerKey) != ESM4::ProcessAction::AttackWindup || deltas.mAttackerFatigue != 0
                || deltas.mVictimHealth != 0 || deltas.mVictimMagicka != 0 || deltas.mVictimFatigue != 0
                || deltas.mVictimBlockFatigue != 0 || !deltas.mConditionChanges.empty() || deltas.mPoisonUse
                || !deltas.mEnchantmentChargeChanges.empty() || deltas.mMeleeEnchantmentEffects || deltas.mKnockback
                || deltas.mAttackerReaction || deltas.mVictimCounterRequested || deltas.mVictimCounter
                || std::any_of(deltas.mDisarms.begin(), deltas.mDisarms.end(),
                    [&](const auto& request) { return request.mOwner != victim; })
                || (deltas.mVictimReaction && deltas.mVictimReaction->mKind != ESM4::MeleeReactionKind::Stagger))
                throw std::invalid_argument("native counter requires its nondamaging phase1 consequence");
        }
        auto attacking = *validateActor(attacker, attackerKey);
        if ((deltas.mVictimCounter && !deltas.mVictimCounterRequested)
            || (deltas.mVictimCounterRequested && (victim.isEmpty() || deltas.mVictimReaction
                || deltas.mVictimFirstPerson || deltas.mVictimRetiringSequence || deltas.mVictimSlot0Source
                || deltas.mVictimFirstPersonSlot0Source || deltas.mAttackerReaction || !deltas.mDisarms.empty()
                || !deltas.mAttackerHeldSources.empty() || !deltas.mVictimHeldSources.empty())))
            throw std::invalid_argument("native defensive Counter cannot also request BlockHit/Recoil");
        if (findActorLife(attackerKey)->mPhase != ESM4::ActorLifePhase::Alive && !continuation)
            return nullptr;
        for (const float delta : {deltas.mAttackerFatigue, deltas.mVictimHealth,
                 deltas.mVictimFatigue, deltas.mVictimMagicka, deltas.mVictimBlockFatigue})
            if (!std::isfinite(delta))
                throw std::invalid_argument("native physical contact requires finite resource deltas");
        if (deltas.mVictimDefaultParalysisPower
            && (!std::isfinite(*deltas.mVictimDefaultParalysisPower) || *deltas.mVictimDefaultParalysisPower < 0.f))
            throw std::invalid_argument("invalid native default paralysis caster power");
        if (deltas.mRandomTransition)
        {
            const auto& request = *deltas.mRandomTransition;
            if (victim.isEmpty() || request.mExpectedState != mCombatRngState
                || prepareCombatRandom(request.mDraws).mNextState != request.mNextState)
                throw std::invalid_argument("invalid or stale native physical contact random transition");
        }
        ESM4::validateEssentialRecoverySettings(recovery);
        if (deltas.mVictimDisease)
        {
            const auto& disease = *deltas.mVictimDisease;
            if (continuation || victim.isEmpty() || !player || victim != player->getPlayer()
                || disease.mSpellType != ESM4::SpellData::Disease || disease.mEffects.empty()
                || !std::all_of(disease.mEffects.begin(), disease.mEffects.end(), [](const auto& effect) {
                    return effect.mCode == ESM::fourCC("DRAT") && ESM4::AV::isAttribute(effect.mValues.mActorValue);
                }))
                throw std::invalid_argument("unsupported native contact disease grant");
        }
        const auto change = [&](ESM4::RuntimeActorValues& values, const MWWorld::Ptr& ptr,
                                std::uint8_t av, float delta) {
            if (delta != 0 && ESM4::actorValueModifierRequestAllowed(values.mOwner, av, delta,
                    {playerGodMode, canSpendFatigue(ptr)}))
                values.mValues[av] = ESM4::changeActorValueModifier(
                    values.mValues[av], values.mOwner, av, ESM4::ActorValueModifier::Damage, delta);
        };
        const auto spendFatigue = [&](ESM4::RuntimeActorValues& values, const MWWorld::Ptr& ptr, float delta) {
            if (delta >= 0 || !canSpendFatigue(ptr))
                return;
            const float current = values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::composeActorValue(values.mValues[ESM4::AV::Fatigue], values.mOwner, values.mProcess)
                : nonPlayerFloat(values, ESM4::AV::Fatigue, findActorBase(values.mBase));
            const float debit = ESM4::fatigueExpenditureDebit(current, delta);
            change(values, ptr, ESM4::AV::Fatigue, -debit);
        };
        std::optional<ESM4::RuntimeActorValues> receiving;
        std::optional<ESM4::RuntimeActorLife> receivingLife;
        std::optional<PreparedLifeTransition> transition;
        ESM::FormKey victimKey;
        if (victim.isEmpty())
        {
            if (deltas.mAttackerReaction || deltas.mVictimReaction
                || deltas.mAttackerRetiringSequence || deltas.mVictimRetiringSequence
                || deltas.mAttackerFirstPerson || deltas.mVictimFirstPerson
                || deltas.mAttackerSlot0Source || deltas.mVictimSlot0Source
                || deltas.mAttackerFirstPersonSlot0Source || deltas.mVictimFirstPersonSlot0Source
                || !deltas.mAttackerHeldSources.empty() || !deltas.mVictimHeldSources.empty()
                || deltas.mAttackerHeldEquipment || deltas.mVictimHeldEquipment)
                throw std::invalid_argument("native missed swing cannot start contact reactions");
            if (deltas.mWeaponAbsorb || deltas.mVictimHealth != 0 || deltas.mVictimMagicka != 0
                || deltas.mVictimFatigue != 0 || deltas.mVictimBlockFatigue != 0 || deltas.mMeleeEnchantmentEffects)
                throw std::invalid_argument("native missed swing cannot change victim resources");
        }
        else
        {
            victimKey = actorKey(victim);
            if (attackerKey == victimKey)
                throw std::invalid_argument("native physical contact cannot target its own attacker");
            receiving = *validateActor(victim, victimKey);
            receivingLife = *findActorLife(victimKey);
            if (receivingLife->mPhase == ESM4::ActorLifePhase::Dead && !continuation)
                return nullptr;
            if (deltas.mVictimDisease)
            {
                // Disease DRAT effects use Maximum ownership, without shared
                // base writes. Endurance can also stage a terminal/essential
                // entry; retain that life candidate and publish its event once
                // through the contact transaction below.
                auto diseaseOwner = *this;
                const std::span disease(deltas.mVictimDisease.get(), std::size_t{1});
                diseaseOwner.preparePlayerPassiveGrants(*receiving, disease, playerBase,
                    victimEssential, recovery, playerGodMode);
                receivingLife = *diseaseOwner.findActorLife(victimKey);
            }
            if (const auto& absorb = deltas.mWeaponAbsorb)
            {
                const auto av = absorb->mActorValue;
                const float debit = av == ESM4::AV::Health ? -deltas.mVictimHealth : -deltas.mVictimMagicka;
                if ((av != ESM4::AV::Health && av != ESM4::AV::Magicka) || deltas.mEnchantmentChargeChanges.empty()
                    || !std::isfinite(absorb->mAmount) || absorb->mAmount < 0 || absorb->mAmount > debit)
                    throw std::invalid_argument("invalid native weapon absorb transfer");
                if (!(playerGodMode && receiving->mOwner == ESM4::ActorValueOwner::Player))
                    change(attacking, attacker, av, absorb->mAmount);
            }
            spendFatigue(*receiving, victim, deltas.mVictimBlockFatigue);
            change(*receiving, victim, ESM4::AV::Health, deltas.mVictimHealth);
            change(*receiving, victim, ESM4::AV::Magicka, deltas.mVictimMagicka);
            change(*receiving, victim, ESM4::AV::Fatigue, deltas.mVictimFatigue);
            if (receiving->mOwner == ESM4::ActorValueOwner::Player)
                preparePlayerValues(*receiving, playerBase);
            if (receivingLife->mPhase == ESM4::ActorLifePhase::Alive && deltas.mVictimHealth < 0
                && !(playerGodMode && receiving->mOwner == ESM4::ActorValueOwner::Player))
                receivingLife = prepareHealthReaction(*receiving, victimEssential, recovery, playerGodMode, attackerKey);
            if (const auto& effects = deltas.mMeleeEnchantmentEffects)
            {
                const auto valid = [](float value) { return std::isfinite(value) && value >= 0; };
                if (deltas.mEnchantmentChargeChanges.empty() || !effects->mEnchantment.isContent()
                    || !valid(effects->mSpeechcraft) || !valid(effects->mAbsorbDuration)
                    || !valid(effects->mSilenceDuration) || !valid(effects->mHealthDamageRate)
                    || !valid(effects->mHealthDamageDuration) || !valid(effects->mTurnUndeadDuration)
                    || !valid(effects->mMagicWeakness) || !valid(effects->mMagicWeaknessDuration)
                    || (effects->mSpeechcraft > 0 && effects->mAbsorbDuration == 0)
                    || (effects->mHealthDamageRate > 0 && effects->mHealthDamageDuration == 0)
                    || (effects->mMagicWeakness > 0 && effects->mMagicWeaknessDuration == 0))
                    throw std::invalid_argument("invalid timed melee enchantment contact request");
                // Stage self effects alongside charge and damage, including
                // on a lethal strike. Only the victim's effects require survival.
                const auto& store = *MWBase::Environment::get().getESMStore();
                if (const auto* source = store.search<ESM4::Enchantment>(effects->mEnchantment))
                    if (const auto* light = ESM4::strikeLight(source->mEffects))
                        ESM4::refreshStrikeLight(attacking, effects->mEnchantment, *light);
                if (receivingLife->mPhase == ESM4::ActorLifePhase::Alive)
                {
                    if (effects->mSpeechcraft > 0)
                    {
                        applyTimedEnchantmentModifier(*receiving, {effects->mEnchantment, attackerKey,
                            nonPlayerValueIndex(victim.getType() == ESM::REC_CREA4, ESM4::AV::Speechcraft),
                            -effects->mSpeechcraft, effects->mAbsorbDuration});
                        applyTimedEnchantmentModifier(attacking, {effects->mEnchantment, victimKey,
                            nonPlayerValueIndex(attacker.getType() == ESM::REC_CREA4, ESM4::AV::Speechcraft),
                            effects->mSpeechcraft, effects->mAbsorbDuration});
                    }
                    if (effects->mSilenceDuration > 0)
                        applyTimedEnchantmentModifier(*receiving,
                            {effects->mEnchantment, attackerKey, ESM4::AV::Silence, 1, effects->mSilenceDuration});
                    if (effects->mHealthDamageRate > 0)
                        applyTimedEnchantmentModifier(*receiving, {effects->mEnchantment, attackerKey,
                            ESM4::AV::Health, -effects->mHealthDamageRate, effects->mHealthDamageDuration});
                    if (effects->mTurnUndeadDuration > 0)
                        applyTimedEnchantmentModifier(*receiving, {effects->mEnchantment, attackerKey,
                            ESM4::RuntimeMeleeEnchantmentModifier::TurnUndead, 1, effects->mTurnUndeadDuration});
                    if (effects->mMagicWeakness > 0)
                        applyTimedEnchantmentModifier(*receiving, {effects->mEnchantment, attackerKey,
                            ESM4::AV::ResistMagic, -effects->mMagicWeakness, effects->mMagicWeaknessDuration});
                    if (!effects->mTimedMagic.empty()
                        && !(playerGodMode && receiving->mOwner == ESM4::ActorValueOwner::Player))
                    {
                        ESM4::removeTimedMagic(*receiving, effects->mEnchantment, ESM4::MagicOrigin::Strike);
                        if (!ESM4::applyTimedMagic(*receiving, effects->mEnchantment, ESM4::MagicOrigin::Strike,
                                effects->mTimedMagic))
                            throw std::invalid_argument("invalid native timed weapon magic");
                        receivingLife = prepareHealthReaction(
                            *receiving, victimEssential, recovery, playerGodMode, attackerKey);
                    }
                }
            }
            if (deltas.mVictimDefaultParalysisPower && receiving->mOwner != ESM4::ActorValueOwner::Player
                && *deltas.mVictimDefaultParalysisPower != 1.f)
                throw std::invalid_argument("native nonplayer default paralysis caster power must be one");
            if (deltas.mVictimDefaultParalysisPower
                && receivingLife->mPhase == ESM4::ActorLifePhase::Alive
                && (receiving->mOwner == ESM4::ActorValueOwner::Player
                    || receiving->mProcess == ESM4::ActorValueProcess::Active)
                && !(playerGodMode && receiving->mOwner == ESM4::ActorValueOwner::Player))
            {
                std::vector<ESM4::CombatParalysisState> prior;
                prior.reserve(receiving->mMeleeParalysis.size());
                for (const auto& effect : receiving->mMeleeParalysis)
                {
                    if (effect.mCauseAction == id)
                        throw std::invalid_argument("duplicate native melee paralysis contact cause");
                    prior.push_back(effect.mState);
                }
                const auto resistance = [&](std::uint8_t av) {
                    // Player self-casts bypass target resistance. NPC self-casts still check it.
                    return receiving->mOwner == ESM4::ActorValueOwner::Player ? 0.f
                        : nonPlayerFloat(*receiving, av, findActorBase(receiving->mBase));
                };
                if (const auto admission
                    = ESM4::resolveDefaultCombatParalysisAdmission(prior, resistance(ESM4::AV::ResistMagic),
                        resistance(ESM4::AV::ResistParalysis), *deltas.mVictimDefaultParalysisPower))
                {
                    if (admission->mReplaced)
                    {
                        receiving->mMeleeParalysis[*admission->mReplaced].mState = admission->mReplacement.mState;
                        if (admission->mReplacement.mRemove)
                        {
                            changeMeleeParalysisModifier(*receiving, ESM4::ActorValueModifier::Damage, 0.f);
                            changeMeleeParalysisModifier(*receiving, ESM4::ActorValueModifier::Maximum, -1.f);
                        }
                    }
                    receiving->mMeleeParalysis.insert(
                        receiving->mMeleeParalysis.begin() + admission->mInsertion, {id, admission->mIncoming});
                }
            }
            receiving->validate();
            if (!continuation) transition = prepareLifeTransition(*receivingLife);
        }
        std::optional<decltype(mGetUpPlayback)> physicalHitGraph;
        std::optional<ESM4::RuntimeGetUpPlayback> expectedPhysicalHitGraph;
        if (deltas.mVictimPhysicalHit)
        {
            if (!receiving || !receivingLife)
                throw std::invalid_argument("physical hit requires a receiving actor");
            // Native active living process0 admits the hit. Other process/life
            // states still spend the phase right without a body or force.
            if (receivingLife->mPhase == ESM4::ActorLifePhase::Alive
                && receiving->mProcess == ESM4::ActorValueProcess::Active
                && receiving->mProcessKnockedState == ESM4::Knocked::Upright)
            {
                expectedPhysicalHitGraph = getUpPlayback(victimKey);
                auto graph = expectedPhysicalHitGraph.value_or(ESM4::RuntimeGetUpPlayback{});
                if (graph.mPhysicalHit)
                    throw std::invalid_argument("physical hit cannot replace an unrecovered contact");
                graph.mPhysicalHit = deltas.mVictimPhysicalHit;
                graph.validate(findAnimationClock(victimKey));
                physicalHitGraph.emplace();
                physicalHitGraph->emplace(victimKey, std::move(graph));
                receiving->mProcessKnockedState = ESM4::Knocked::HitEntry;
                receiving->validate();
            }
        }
        spendFatigue(attacking, attacker, deltas.mAttackerFatigue);
        std::optional<decltype(mActorKnockback)> knockback;
        std::optional<ESM4::TimedKnockbackState> expectedKnockback;
        if (deltas.mKnockback)
        {
            if (!receiving || receiving->mOwner != ESM4::ActorValueOwner::NonPlayer
                || (victim.getType() != ESM::REC_NPC_4 && victim.getType() != ESM::REC_CREA4))
                throw std::invalid_argument("native timed contact knockback requires a native nonplayer victim");
            const auto& request = *deltas.mKnockback;
            const auto* base = findActorBase(receiving->mBase);
            const float force = ESM4::damageKnockback(nonPlayerInteger(*receiving, ESM4::AV::Agility, base),
                nonPlayerInteger(*receiving, ESM4::AV::Luck, base),
                ESM4::combatFatigueRatio(nonPlayerFloat(*receiving, ESM4::AV::Fatigue, base), request.mBaseFatigue),
                request.mDamage, request.mSettings, request.mPhysical);
            const auto vector = ESM4::nativeKnockbackVector(request.mDelta, force);
            knockback.emplace();
            const auto found = mActorKnockback.find(victimKey);
            if (found != mActorKnockback.end()) expectedKnockback = found->second;
            const auto previous = expectedKnockback.value_or(ESM4::TimedKnockbackState{});
            const auto pulse = ESM4::replaceNativeKnockback(previous, vector, request.mSettings.mDuration);
            if (pulse != ESM4::TimedKnockbackState{})
                knockback->insert_or_assign(victimKey, pulse);
        }
        if (attacking.mOwner == ESM4::ActorValueOwner::Player)
            preparePlayerValues(attacking, playerBase);
        attacking.validate();
        std::unique_ptr<OblivionActorProjection> playerView;
        std::unique_ptr<PreparedNonPlayerView> attackerView;
        std::unique_ptr<PreparedNonPlayerView> victimView;
        const auto prepareView = [&](const MWWorld::Ptr& ptr, const ESM4::RuntimeActorValues& values,
                                     const ESM4::RuntimeActorLife* life,
                                     std::unique_ptr<PreparedNonPlayerView>& npcView) {
            if (values.mOwner == ESM4::ActorValueOwner::Player)
                playerView = std::make_unique<OblivionActorProjection>(
                    ptr.getClass().getNpcStats(ptr), actorProjection(values, nullptr, life, mPlayerApparelModifiers));
            else
                npcView = std::make_unique<PreparedNonPlayerView>(ptr, values, findActorBase(values.mBase), life);
        };
        enum class HeldEquipmentEffect { WeaponRelease, ShieldReset };
        std::vector<std::pair<ESM::FormKey, HeldEquipmentEffect>> heldEquipmentEffects;
        std::set<ESM::FormKey> equipmentOwners;
        std::vector<PreparedPhysicalContact::Impl::Condition> conditions;
        const auto nativeEquipment = [](const MWWorld::Ptr& item) {
            const auto& itemId = item.getCellRef().getRefId();
            if (itemId.is<ESM::FormId>())
                return true;
            if (!itemId.is<ESM::GeneratedRefId>())
                return false;
            return MWWorld::itemEnchantment(*MWBase::Environment::get().getESMStore(), itemId) != nullptr;
        };
        conditions.reserve(deltas.mConditionChanges.size());
        std::vector<PreparedPhysicalContact::Impl::Unequip> unequips;
        if (victim.isEmpty() && !deltas.mConditionChanges.empty())
            throw std::invalid_argument("native missed swing cannot change equipment condition");
        for (const auto& request : deltas.mConditionChanges)
        {
            if (request.mOwner != attacker && request.mOwner != victim)
                throw std::invalid_argument("native contact condition owner is not a participant");
            if (request.mItem.isEmpty()
                || (request.mItem.getType() != ESM::REC_WEAP && request.mItem.getType() != ESM::REC_ARMO)
                || !nativeEquipment(request.mItem))
                throw std::invalid_argument("native contact condition requires a native weapon or armor instance");
            if ((request.mExpectedExtraScale && !std::isfinite(*request.mExpectedExtraScale))
                || !std::isfinite(request.mCondition) || request.mCondition < 0
                || !std::isfinite(request.mExpectedRemainder)
                || (request.mExpectedNativeCondition
                    && (!std::isfinite(*request.mExpectedNativeCondition) || *request.mExpectedNativeCondition < 0)))
                throw std::invalid_argument("invalid native contact condition publication");
            auto& inventory = request.mOwner.getClass().getInventoryStore(request.mOwner);
            if (request.mItem.getContainerStore() != &inventory || !inventory.isEquipped(request.mItem))
                throw std::invalid_argument("native contact condition requires owned equipped equipment");
            auto found = std::find_if(conditions.begin(), conditions.end(),
                [&](const auto& prepared) { return prepared.mItem == request.mItem; });
            if (request.mBreakDisposition > OblivionWeaponBreakDisposition::Drop)
                throw std::invalid_argument("invalid native weapon break disposition");
            if (found != conditions.end() && (request.mBreakDisposition != OblivionWeaponBreakDisposition::None
                || found->mBreakDisposition != OblivionWeaponBreakDisposition::None))
                throw std::invalid_argument("duplicate native break condition request");
            if (found == conditions.end())
            {
                const bool isPlayer = player && request.mOwner == player->getPlayer();
                conditions.push_back({request.mItem, request.mItem.getCellRef(), !(playerGodMode && isPlayer),
                    request.mBreakDisposition});
                found = std::prev(conditions.end());
            }
            auto& ref = found->mReference;
            if (request.mExpectedCount != 1 || ref.getCount() != request.mExpectedCount
                || ref.getNativeItemCondition() != request.mExpectedNativeCondition
                || !ref.hasNativeItemScale(request.mExpectedExtraScale)
                || ref.getCharge() != request.mExpectedCharge
                || ref.getChargeIntRemainder() != request.mExpectedRemainder)
                throw std::invalid_argument("stale or stacked native contact condition request");
            if (request.mBreakDisposition != OblivionWeaponBreakDisposition::None)
            {
                int slot = MWWorld::InventoryStore::Slot_CarriedRight;
                if (request.mItem.getType() == ESM::REC_ARMO)
                {
                    // Native caller resolves the winning ARMO. This layer
                    // validates the projected equipment kind and exact slot.
                    if (request.mItem.get<ESM::Armor>()->mBase->mData.mType != ESM::Armor::Shield)
                        throw std::invalid_argument("native break consequence requires a shield projection");
                    slot = MWWorld::InventoryStore::Slot_CarriedLeft;
                }
                else if (request.mItem.getType() != ESM::REC_WEAP)
                    throw std::invalid_argument("native break consequence requires a weapon or shield");
                const auto carried = inventory.getSlot(slot);
                if (request.mCondition != 0 || carried == inventory.end() || *carried != request.mItem)
                    throw std::invalid_argument("native break consequence requires a broken carried item");
                // Do not publish a god-mode break consequence when wear is suppressed.
                if (found->mApply && request.mBreakDisposition == OblivionWeaponBreakDisposition::Unequip)
                    unequips.push_back({request.mItem, &inventory, inventory.prepareUnequip(slot)});
                const auto owner = actorKey(request.mOwner);
                equipmentOwners.insert(owner);
                if (found->mApply)
                {
                    if (request.mItem.getType() == ESM::REC_ARMO)
                        heldEquipmentEffects.emplace_back(owner, HeldEquipmentEffect::ShieldReset);
                    else if (request.mOwner == victim)
                        heldEquipmentEffects.emplace_back(owner, HeldEquipmentEffect::WeaponRelease);
                }
            }
            if (found->mApply)
                ref.setNativeItemCondition(request.mCondition);
        }
        if (victim.isEmpty() && !deltas.mEnchantmentChargeChanges.empty())
            throw std::invalid_argument("native missed swing cannot spend enchantment charge");
        std::set<MWWorld::Ptr> chargedItems;
        for (const auto& request : deltas.mEnchantmentChargeChanges)
        {
            if (request.mOwner != attacker || request.mItem.isEmpty()
                || request.mItem.getType() != ESM::REC_WEAP
                || !nativeEquipment(request.mItem)
                || !std::isfinite(request.mExpectedCharge)
                || (request.mExpectedCharge < 0 && request.mExpectedCharge != -1)
                || !std::isfinite(request.mCharge) || request.mCharge < 0
                || !chargedItems.insert(request.mItem).second)
                throw std::invalid_argument("invalid native contact enchantment charge request");
            auto& inventory = attacker.getClass().getInventoryStore(attacker);
            const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (equipped == inventory.end() || *equipped != request.mItem
                || request.mItem.getContainerStore() != &inventory || request.mItem.getCellRef().getCount() != 1
                || !request.mItem.getCellRef().supportsNativeItemCondition()
                || std::bit_cast<std::uint32_t>(request.mItem.getCellRef().getEnchantmentCharge())
                    != std::bit_cast<std::uint32_t>(request.mExpectedCharge))
                throw std::invalid_argument("stale or unowned native contact enchantment charge request");
            auto found = std::find_if(conditions.begin(), conditions.end(),
                [&](const auto& prepared) { return prepared.mItem == request.mItem; });
            if (found == conditions.end())
            {
                conditions.push_back({request.mItem, request.mItem.getCellRef(), false,
                    OblivionWeaponBreakDisposition::None});
                found = std::prev(conditions.end());
            }
            found->mReference.setEnchantmentCharge(request.mCharge);
            found->mApplyEnchantmentCharge = true;
        }
        if (deltas.mPoisonUse)
        {
            const auto& request = *deltas.mPoisonUse;
            if (victim.isEmpty() || request.mOwner != attacker || request.mItem.isEmpty()
                || request.mItem.getType() != ESM::REC_WEAP
                || !nativeEquipment(request.mItem)
                || request.mExpectedPoison.isNull()
                || !ESM4::weaponPoisonIdentity(request.mExpectedPoison))
                throw std::invalid_argument("invalid native poison contact request");
            auto& inventory = attacker.getClass().getInventoryStore(attacker);
            const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (equipped == inventory.end() || *equipped != request.mItem
                || request.mItem.getContainerStore() != &inventory || request.mItem.getCellRef().getCount() != 1
                || request.mItem.getCellRef().getNativeWeaponPoison() != request.mExpectedPoison)
                throw std::invalid_argument("stale native poison contact request");
            auto found = std::find_if(conditions.begin(), conditions.end(),
                [&](const auto& prepared) { return prepared.mItem == request.mItem; });
            if (found == conditions.end())
            {
                conditions.push_back({request.mItem, request.mItem.getCellRef(), false,
                    OblivionWeaponBreakDisposition::None});
                found = std::prev(conditions.end());
            }
            const auto& store = *MWBase::Environment::get().getESMStore();
            const auto& source = request.mExpectedPoison;
            const auto effects = MWWorld::mixtureEffects(store, source, true);
            const auto* potion = source.isContent() ? store.search<ESM4::Potion>(source) : nullptr;
            if (source.isDynamic() && effects.empty())
                throw std::invalid_argument("invalid crafted poison contact definition");
            // The instant tutorial dose is already included in this strike's health debit.
            if (!effects.empty() && !(potion && ESM4::instantWeaponPoisonDamage(*potion)))
            {
                if (attackerKey != ESM::FormKey::dynamic("player", 1) || !receiving)
                    throw std::invalid_argument("invalid poison contact owner");
                if (receivingLife->mPhase == ESM4::ActorLifePhase::Alive)
                {
                    const float strength = std::max(0.f, 1.f - getNonPlayerValue(victim, ESM4::AV::ResistPoison) * .01f);
                    const auto id = MWWorld::OblivionInventory::sharedId(source);
                    if (id && strength == 1.f && ESM4::craftedWeaponPoison(*store.get<ESM::Potion>().search(*id)))
                        receiving->mWeaponPoisonEffects.push_back({source, attackerKey});
                    else if (!ESM4::applyTimedMagic(*receiving, source, ESM4::MagicOrigin::Poison, effects, strength))
                        throw std::invalid_argument("invalid weapon poison effects");
                }
            }
            found->mApplyPoison = true;
        }
        std::map<ESM::FormKey, ESM4::RuntimeMeleeState> reactionStates;
        std::map<ESM::FormKey, float> reactionClocks;
        std::vector<std::uint64_t> reactionCanceledActions;
        const auto retainSlot3 = [&](auto& view, bool body) {
            if (view.mStrike)
            {
                if (view.mPassiveSequence)
                    throw std::invalid_argument("native Stagger would overwrite a resident passive slot3");
                auto strike = *view.mStrike;
                if (strike.mActionId == id) strike.mContactCommitted = true;
                else if (body && !strike.mContactCommitted)
                    reactionCanceledActions.push_back(strike.mActionId);
                if (strike.mRetirement && !strike.mInactive)
                    view.mRetiringSequences.push_back({strike.mActionId, strike.mAnimationGroup,
                        strike.mAnimationTime, *strike.mSequenceTiming, *strike.mRetirement});
                else if (!strike.mInactive)
                    view.mPassiveSequence = ESM4::RuntimePassiveMeleeSequence{std::move(strike)};
                view.mStrike.reset();
            }
            else if (view.mReaction)
            {
                if (view.mReaction->mKind == ESM4::MeleeReactionKind::Stagger || view.mPassiveSequence)
                    throw std::invalid_argument("unsupported native Stagger slot0 replacement history");
                view.mPassiveSequence = ESM4::RuntimePassiveMeleeSequence{*view.mReaction};
                view.mReaction.reset();
            }
        };
        const auto preserveEquipmentSlot3 = [&](auto& candidate) {
            const auto preserve = [&](auto& view, bool body) {
                if (view.mStrike && !view.mStrike->mSequenceTiming)
                {
                    if (body && view.mStrike->mActionId != id && !view.mStrike->mContactCommitted)
                        reactionCanceledActions.push_back(view.mStrike->mActionId);
                    view.mStrike.reset();
                }
                else retainSlot3(view, body);
            };
            preserve(candidate, true);
            if (candidate.mFirstPerson) preserve(*candidate.mFirstPerson, false);
        };
        const auto equipmentPacket = [&](const ESM::FormKey& owner) -> const auto& {
            return owner == attackerKey ? deltas.mAttackerHeldEquipment : deltas.mVictimHeldEquipment;
        };
        const auto stageHeldEquipment = [&](ESM4::RuntimeActorValues& values,
                                            bool reset, bool fallbackReset) {
            if (values.mProcessAction != ESM4::ProcessAction::Block) return false;
            const auto staged = reactionStates.find(values.mActor);
            const auto* previous = staged != reactionStates.end() ? &staged->second : findMeleeState(values.mActor);
            if (!previous)
            {
                values.mProcessAction
                    = ESM4::ProcessAction::Idle; // Legacy posture has no recoverable sequence history.
                return true;
            }
            auto candidate = *previous;
            const bool typed = !candidate.mHeldBlocks.empty()
                || (candidate.mFirstPerson && !candidate.mFirstPerson->mHeldBlocks.empty());
            const bool resident = residentHeldBlock(candidate) != candidate.mHeldBlocks.end()
                || (candidate.mFirstPerson
                    && residentHeldBlock(*candidate.mFirstPerson) != candidate.mFirstPerson->mHeldBlocks.end());
            if (resident)
            {
                const auto& packet = equipmentPacket(values.mActor);
                if (!packet) throw std::invalid_argument("native held equipment change requires prepared sources");
                const bool playerOwner = values.mOwner == ESM4::ActorValueOwner::Player;
                if ((!playerOwner && packet->mFirstPersonActive)
                    || !std::isfinite(packet->mDefaultBlend) || packet->mDefaultBlend < 0)
                    throw std::invalid_argument("invalid native held equipment view or default blend");
                if (!reset)
                {
                    float duration = packet->mDefaultBlend;
                    const auto* active = packet->mFirstPersonActive
                        ? (candidate.mFirstPerson ? &candidate.mFirstPerson->mHeldBlocks : nullptr)
                        : &candidate.mHeldBlocks;
                    if (active)
                        for (const auto& held : *active)
                            if (held.resident() && !held.mSequenceTiming.mEasing)
                            {
                                const OblivionMeleeSequenceMetadata* source = nullptr;
                                for (const auto& entry : packet->mSequences)
                                    if (entry.mFirstPerson == packet->mFirstPersonActive
                                        && Misc::StringUtils::ciEqual(entry.mGroup, held.mAnimationGroup))
                                    {
                                        if (source) throw std::invalid_argument("ambiguous held equipment release source");
                                        source = &entry;
                                    }
                                if (!source) throw std::invalid_argument("missing held equipment release source");
                                duration = ESM4::meleeBlendDuration({}, source->mBlendFrames, packet->mDefaultBlend);
                            }
                    if (!releaseHeldBlockResidents(candidate, playerOwner, packet->mFirstPersonActive,
                            duration, packet->mSequences))
                    {
                        if (!fallbackReset) return false;
                        reset = true;
                    }
                }
                if (reset) cancelHeldBlockResidents(candidate, packet->mSequences);
            }
            else if (typed && !reset && !fallbackReset)
                return false; // Native release has no resident selected slot1.
            preserveEquipmentSlot3(candidate);
            candidate.mInput = {};
            candidate.mAiIntent.reset();
            candidate.validate();
            reactionStates.insert_or_assign(values.mActor, std::move(candidate));
            values.mProcessAction = ESM4::ProcessAction::Idle;
            return true;
        };
        for (const auto& [owner, effect] : heldEquipmentEffects)
        {
            auto& values = owner == attackerKey ? attacking : *receiving;
            stageHeldEquipment(values, effect == HeldEquipmentEffect::ShieldReset, false);
        }
        std::set<ESM::FormKey> disarmedOwners;
        for (const auto& request : deltas.mDisarms)
        {
            if (victim.isEmpty() || (request.mOwner != attacker && request.mOwner != victim)
                || request.mOwner.isEmpty() || request.mItem.isEmpty()
                || (request.mOwner != (player ? player->getPlayer() : MWWorld::Ptr{})
                    && request.mOwner.getType() != ESM::REC_NPC_4
                    && request.mOwner.getType() != ESM::REC_CREA4) || request.mItem.getType() != ESM::REC_WEAP
                || !request.mItem.getCellRef().getRefId().getIf<ESM::FormId>())
                throw std::invalid_argument("native disarm requires a participant's equipped native actor weapon");
            const auto owner = actorKey(request.mOwner);
            equipmentOwners.insert(owner);
            if (!disarmedOwners.insert(owner).second || mBowStates.contains(owner))
                throw std::invalid_argument("duplicate or unsupported native disarm playback owner");
            auto& values = owner == attackerKey ? attacking : *receiving;
            const auto& life = owner == attackerKey ? *findActorLife(owner) : *receivingLife;
            auto& inventory = request.mOwner.getClass().getInventoryStore(request.mOwner);
            const auto carried = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (values.mProcess != ESM4::ActorValueProcess::Active || !values.mProcessAction
                || request.mOwner.getClass().getCreatureStats(request.mOwner).getDrawState() != DrawState::Weapon
                || carried == inventory.end() || *carried != request.mItem
                || request.mItem.getContainerStore() != &inventory || request.mItem.getCellRef().getCount() != 1)
                throw std::invalid_argument("native disarm lost its active action or drawn equipped weapon");
            for (const auto& condition : deltas.mConditionChanges)
                if (condition.mItem == request.mItem && condition.mBreakDisposition != OblivionWeaponBreakDisposition::None)
                    throw std::invalid_argument("native disarm cannot duplicate a weapon break consequence");
            const auto action = values.mProcessAction;
            const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
            const bool shield = left != inventory.end() && left->getType() == ESM::REC_ARMO
                && left->get<ESM::Armor>()->mBase->mData.mType == ESM::Armor::Shield;
            if (life.mPhase != ESM4::ActorLifePhase::Alive || !action
                || !((*action >= 0 && *action <= ESM4::ProcessAction::ArrowAttached)
                    || (*action == ESM4::ProcessAction::Block && !shield)))
                continue;
            if (*action == ESM4::ProcessAction::Block)
            {
                stageHeldEquipment(values, false, true);
                continue;
            }
            // Old attack actions withdraw without resetting the independent held slot.
            values.mProcessAction = ESM4::ProcessAction::Idle;
            const auto staged = reactionStates.find(owner);
            const auto* previous = staged != reactionStates.end() ? &staged->second : findMeleeState(owner);
            if (previous)
            {
                auto candidate = *previous;
                preserveEquipmentSlot3(candidate);
                candidate.mInput = {};
                candidate.validate();
                reactionStates.insert_or_assign(owner, std::move(candidate));
            }
        }
        if ((deltas.mAttackerHeldEquipment && !equipmentOwners.contains(attackerKey))
            || (deltas.mVictimHeldEquipment && !equipmentOwners.contains(victimKey)))
            throw std::invalid_argument("unowned held equipment source packet");

        const auto prepareReaction = [&](const std::optional<ESM4::RuntimeMeleeReaction>& request,
                                         const std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing,
                                         const std::optional<ESM4::RuntimeFirstPersonMeleeState>& firstPerson,
                                         const std::optional<OblivionMeleeSlot0Source>& slot0,
                                         const std::optional<OblivionMeleeSlot0Source>& firstSlot0,
                                         ESM4::RuntimeActorValues& values, const ESM4::RuntimeActorLife& life) {
            const auto staged = reactionStates.find(values.mActor);
            const auto preserveEquipmentHeld = [&](auto& candidate) {
                if (staged == reactionStates.end()) return;
                candidate.mHeldBlocks = staged->second.mHeldBlocks;
                if (candidate.mFirstPerson && staged->second.mFirstPerson)
                    candidate.mFirstPerson->mHeldBlocks = staged->second.mFirstPerson->mHeldBlocks;
            };
            // Recoil/BlockHit replaces the original slot3 directly. Stagger
            // keeps the passive slot3 history already staged by disarm.
            const bool slot3Replacement = request && request->mKind != ESM4::MeleeReactionKind::Stagger;
            const auto* previous = staged == reactionStates.end() || slot3Replacement
                ? findMeleeState(values.mActor) : &staged->second;
            if (!request)
            {
                if (outgoing || slot0 || firstSlot0)
                    throw std::invalid_argument("native outgoing sequence requires a replacement reaction");
                if (firstPerson) throw std::invalid_argument("native first-person mirror requires a body reaction");
                // Equipment consequences can withdraw action6 independently
                // of starting another sequence. Retire its old ownership in
                // the same transaction, before any observer can save it.
                if (previous && previous->mReaction && life.mPhase == ESM4::ActorLifePhase::Alive
                    && values.mProcessAction != previous->mReaction->processAction())
                {
                    auto candidate = *previous;
                    preserveEquipmentSlot3(candidate);
                    candidate.mInput = {};
                    reactionStates.insert_or_assign(values.mActor, std::move(candidate));
                }
                return;
            }
            request->validate();
            const auto& timing = request->mSequenceTiming;
            if (request->mKind == ESM4::MeleeReactionKind::Stagger
                && (!previous || !previous->mReaction
                    || previous->mReaction->mKind != ESM4::MeleeReactionKind::Stagger))
            {
                // Stagger changes the action without retiring the previous visual sequence.
                const auto fresh = [&](const ESM4::RuntimeMeleeReaction& reaction,
                                       const ESM4::RuntimeRetiringMeleeSequence* detached,
                                       const std::optional<OblivionMeleeSlot0Source>& source, float clock) {
                    reaction.validate();
                    const auto& frame = reaction.mSequenceTiming;
                    const bool capturedOffset = reaction.mPoseSnapshot && frame.mOffset
                        && std::bit_cast<std::uint32_t>(*frame.mOffset) == 0;
                    if (reaction.mKind != ESM4::MeleeReactionKind::Stagger || reaction.mContactId != id
                        || reaction.mAnimationTime != 0 || reaction.mStarted || reaction.mInactive || reaction.mRetirement
                        || frame.mOffset.has_value() != capturedOffset || frame.mEaseStart || frame.mLastInput
                        || frame.mWeightedTime != 0 || frame.mOutputTime != 0 || frame.mEaseEnd < 0
                        || frame.mEasing != (frame.mEaseEnd > 0)
                        || (frame.mEasing && !reaction.mPoseSnapshot && !source))
                        throw std::invalid_argument("invalid fresh native Stagger slot0 activation");
                    if (source)
                    {
                        source->validate();
                        if (std::bit_cast<std::uint32_t>(source->mClock) != std::bit_cast<std::uint32_t>(clock)
                            || !frame.mEasing || reaction.mPoseSnapshot || !detached
                            || source->mGroup == reaction.mAnimationGroup
                            || *detached != source->retire(id, frame.mEaseEnd))
                            throw std::invalid_argument("stale or invalid Stagger slot0 crossfade source");
                    }
                    else if (detached)
                        throw std::invalid_argument("Stagger outgoing slot0 requires its adoption sample");
                };
                fresh(*request, outgoing ? &*outgoing : nullptr, slot0, animationClock(values.mActor));
                if (values.mProcess != ESM4::ActorValueProcess::Active || !values.mProcessAction
                    || values.mProcessAction == ESM4::ProcessAction::Stagger
                    || life.mPhase != ESM4::ActorLifePhase::Alive || mBowStates.contains(values.mActor))
                    throw std::invalid_argument("unsupported native Stagger contact owner or slot0 source");
                if (firstPerson)
                {
                    firstPerson->validate();
                    if (values.mOwner != ESM4::ActorValueOwner::Player || !firstPerson->mReaction
                        || firstPerson->mStrike || firstPerson->mPassiveSequence || firstPerson->mRetiringSequences.size() > 1)
                        throw std::invalid_argument("invalid native Stagger first-person activation packet");
                    fresh(*firstPerson->mReaction, firstPerson->mRetiringSequences.empty() ? nullptr
                        : &firstPerson->mRetiringSequences.front(), firstSlot0, firstPerson->mClock);
                    const float expected = previous && previous->mFirstPerson ? previous->mFirstPerson->mClock
                        : animationClock(values.mActor);
                    if (std::bit_cast<std::uint32_t>(firstPerson->mClock) != std::bit_cast<std::uint32_t>(expected)
                        || (previous && previous->mFirstPerson && previous->mFirstPerson->mReaction
                            && previous->mFirstPerson->mReaction->mKind == ESM4::MeleeReactionKind::Stagger))
                        throw std::invalid_argument("stale or unsupported native Stagger first-person slot0 source");
                }
                else if (firstSlot0 || (previous && previous->mFirstPerson))
                    throw std::invalid_argument("native Stagger requires its existing first-person view packet");
                auto candidate = previous ? *previous : ESM4::RuntimeMeleeState{};
                const auto appendSlot0 = [&](auto& history, const auto& source, const auto& incoming) {
                    for (const auto& old : history)
                        if (old.mAnimationGroup == incoming.mAnimationGroup
                            || (source && old.mAnimationGroup == source->mGroup))
                            throw std::invalid_argument("Stagger activation collides with a retiring cached resource");
                    if (source) history.push_back(source->retire(id, incoming.mSequenceTiming.mEaseEnd));
                };
                appendSlot0(candidate.mRetiringSequences, slot0, *request);
                retainSlot3(candidate, true);
                candidate.mInput = {};
                candidate.mDodge.reset();
                candidate.mReaction = *request;
                if (firstPerson)
                {
                    auto mirror = candidate.mFirstPerson.value_or(ESM4::RuntimeFirstPersonMeleeState{});
                    mirror.mClock = firstPerson->mClock;
                    appendSlot0(mirror.mRetiringSequences, firstSlot0, *firstPerson->mReaction);
                    retainSlot3(mirror, false);
                    mirror.mReaction = firstPerson->mReaction;
                    candidate.mFirstPerson = std::move(mirror);
                }
                if (candidate.mAiIntent && receivingLife && receivingLife->mPhase != ESM4::ActorLifePhase::Alive
                    && candidate.mAiIntent->mTarget == victimKey)
                    candidate.mAiIntent.reset();
                preserveEquipmentHeld(candidate);
                candidate.validate();
                reactionStates.insert_or_assign(values.mActor, std::move(candidate));
                if (!mAnimationClocks.contains(values.mActor)) reactionClocks.emplace(values.mActor, 0.f);
                values.mProcessAction = request->processAction();
                return;
            }
            if (slot0 || firstSlot0)
                throw std::invalid_argument("slot0 adoption requires fresh Stagger activation");
            if (values.mOwner == ESM4::ActorValueOwner::Player && firstPerson
                && request->mKind != ESM4::MeleeReactionKind::Stagger)
            {
                firstPerson->validate();
                const float expectedClock = previous && previous->mFirstPerson
                    ? previous->mFirstPerson->mClock : animationClock(values.mActor);
                if (!firstPerson->mReaction || firstPerson->mStrike || firstPerson->mRetiringSequences.size() > 1
                    || firstPerson->mReaction->mKind != request->mKind
                    || std::bit_cast<std::uint32_t>(firstPerson->mClock) != std::bit_cast<std::uint32_t>(expectedClock)
                    || values.mProcess != ESM4::ActorValueProcess::Active || !values.mProcessAction
                    || values.mProcessAction == ESM4::ProcessAction::Stagger
                    || life.mPhase != ESM4::ActorLifePhase::Alive || mBowStates.contains(values.mActor)
                    || (previous && previous->mReaction
                        && values.mProcessAction != previous->mReaction->processAction())
                    || (previous && previous->mStrike && (!previous->mFirstPerson || !previous->mFirstPerson->mStrike)))
                    throw std::invalid_argument("invalid paired Player contact reaction ownership");
                auto candidate = previous ? *previous : ESM4::RuntimeMeleeState{};
                // Slot3 can remain resident after the body/first Stagger
                // action recovers. It still supplies activation history, but
                // its canceled/consumed cause cannot regain contact authority.
                if (previous && ((previous->mReaction
                        && previous->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)
                    || (previous->mFirstPerson && previous->mFirstPerson->mReaction
                        && previous->mFirstPerson->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)))
                    throw std::invalid_argument("paired slot3 reaction cannot replace owned Stagger slot0");
                const auto replaceView = [&](const OblivionMeleeSlot3Source& old,
                                             const ESM4::RuntimeMeleeReaction& incoming,
                                             const ESM4::RuntimeRetiringMeleeSequence* detached,
                                             std::vector<ESM4::RuntimeRetiringMeleeSequence>& history) {
                    incoming.validate();
                    const auto& fresh = incoming.mSequenceTiming;
                    const bool capturedOffset = incoming.mPoseSnapshot && fresh.mOffset
                        && std::bit_cast<std::uint32_t>(*fresh.mOffset) == 0;
                    if (incoming.mContactId != id || incoming.mAnimationTime != 0
                        || incoming.mStarted || incoming.mInactive || incoming.mRetirement
                        || fresh.mOffset.has_value() != capturedOffset || fresh.mEaseStart || fresh.mLastInput
                        || fresh.mWeightedTime != 0 || fresh.mOutputTime != 0 || fresh.mEaseEnd < 0
                        || fresh.mEasing != (fresh.mEaseEnd > 0)
                        || (old.mReactionKind && old.mGroup == incoming.mAnimationGroup
                            && *old.mReactionKind != incoming.mKind)
                        || (old && (!old.mTiming || !fresh.mEasing)))
                        throw std::invalid_argument("unsupported paired Player reaction activation history");
                    if (old && (old.mCauseConsumed ? !isActionConsumed(old.mCause)
                            : !isActionPending(old.mCause, values.mActor)))
                        throw std::invalid_argument("paired Player reaction lost its outgoing causal action");
                    if (old.mTiming && !old.mInactive && !old.mTiming->mEasing && !old.mPose
                        && old.mGroup != incoming.mAnimationGroup && !old.mTiming->mOffset)
                        throw std::invalid_argument("paired Player outgoing source has no manager history");
                    const bool crossfade = old.mTiming && !old.mInactive && old.mTiming->mOffset
                        && !old.mTiming->mEasing && !old.mPose && old.mGroup != incoming.mAnimationGroup && fresh.mEasing;
                    if (bool(detached) != crossfade || (fresh.mEasing
                            && incoming.mPoseSnapshot.has_value() == crossfade))
                        throw std::invalid_argument("paired Player reaction lost its capture/crossfade source");
                    for (const auto& sequence : history)
                        if (sequence.mAnimationGroup == incoming.mAnimationGroup
                            || (detached && sequence.mAnimationGroup == detached->mAnimationGroup))
                            throw std::invalid_argument("paired Player reaction collides with outgoing history");
                    if (detached)
                    {
                        const ESM4::RuntimeRetiringMeleeSequence expected{
                            old.mCause, std::string(old.mGroup), old.mAnimationTime, *old.mTiming, {fresh.mEaseEnd, {}}};
                        if (*detached != expected)
                            throw std::invalid_argument("paired Player reaction changed outgoing timing or identity");
                        history.push_back(expected);
                    }
                };
                replaceView(oblivionMeleeSlot3Source(previous), *request,
                    outgoing ? &*outgoing : nullptr, candidate.mRetiringSequences);
                auto mirror = candidate.mFirstPerson.value_or(ESM4::RuntimeFirstPersonMeleeState{expectedClock, {}});
                replaceView(oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                    *firstPerson->mReaction, firstPerson->mRetiringSequences.empty()
                        ? nullptr : &firstPerson->mRetiringSequences.front(), mirror.mRetiringSequences);
                if (candidate.mStrike && !candidate.mStrike->mContactCommitted && candidate.mStrike->mActionId != id)
                    reactionCanceledActions.push_back(candidate.mStrike->mActionId);
                candidate.mStrike.reset();
                candidate.mPassiveSequence.reset();
                candidate.mInput = {};
                candidate.mDodge.reset();
                candidate.mReaction = *request;
                mirror.mStrike.reset();
                mirror.mPassiveSequence.reset();
                mirror.mReaction = firstPerson->mReaction;
                candidate.mFirstPerson = std::move(mirror);
                if (candidate.mAiIntent && receivingLife && receivingLife->mPhase != ESM4::ActorLifePhase::Alive
                    && candidate.mAiIntent->mTarget == victimKey)
                    candidate.mAiIntent.reset();
                preserveEquipmentHeld(candidate);
                candidate.validate();
                reactionStates.insert_or_assign(values.mActor, std::move(candidate));
                if (!mAnimationClocks.contains(values.mActor)) reactionClocks.emplace(values.mActor, 0.f);
                values.mProcessAction = request->processAction();
                return;
            }
            const bool cachedRestart = previous && previous->mReaction
                && request->mKind != ESM4::MeleeReactionKind::Stagger
                && previous->mReaction->mKind == request->mKind
                && previous->mReaction->mAnimationGroup == request->mAnimationGroup
                && !timing.mEasing && timing.mEaseEnd == 0 && !outgoing
                && std::none_of(previous->mRetiringSequences.begin(), previous->mRetiringSequences.end(),
                    [&](const auto& sequence) { return sequence.mAnimationGroup == request->mAnimationGroup; });
            // Crossfade only when the new sequence uses a different resource.
            const bool reactionCrossfade = previous && previous->mReaction && !previous->mStrike
                && outgoing && request->mKind != ESM4::MeleeReactionKind::Stagger
                && previous->mReaction->mKind != ESM4::MeleeReactionKind::Stagger
                && previous->mReaction->mStarted && !previous->mReaction->mInactive
                && !previous->mReaction->mRetirement && !previous->mReaction->mPoseSnapshot
                && !previous->mReaction->mSequenceTiming.mEasing
                && previous->mReaction->mSequenceTiming.mOffset
                && previous->mReaction->mSequenceTiming.mLastInput
                && values.mProcessAction == previous->mReaction->processAction()
                && previous->mReaction->mAnimationGroup != request->mAnimationGroup
                && timing.mEasing && timing.mEaseEnd > 0 && !request->mPoseSnapshot
                && std::none_of(previous->mRetiringSequences.begin(), previous->mRetiringSequences.end(),
                    [&](const auto& sequence) {
                        return sequence.mAnimationGroup == request->mAnimationGroup
                            || sequence.mAnimationGroup == previous->mReaction->mAnimationGroup;
                    });
            const bool capturedOffset = request->mPoseSnapshot && timing.mOffset
                && std::bit_cast<std::uint32_t>(*timing.mOffset) == 0;
            if (request->mContactId != id || request->mAnimationTime != 0 || request->mStarted || request->mInactive
                || request->mRetirement || timing.mOffset.has_value() != capturedOffset || timing.mEaseStart || timing.mLastInput
                || timing.mWeightedTime != 0 || timing.mOutputTime != 0 || timing.mEaseEnd < 0
                || timing.mEasing != (timing.mEaseEnd > 0)
                || values.mProcess != ESM4::ActorValueProcess::Active || !values.mProcessAction
                || values.mProcessAction == ESM4::ProcessAction::Stagger || life.mPhase != ESM4::ActorLifePhase::Alive
                || (previous && previous->mReaction && !cachedRestart && !reactionCrossfade)
                || mBowStates.contains(values.mActor))
                throw std::invalid_argument("invalid or unsupported native contact reaction start");
            auto candidate = previous ? *previous : ESM4::RuntimeMeleeState{};
            // Reusing the resident resource restarts it in place.
            if (outgoing)
            {
                outgoing->validate();
                const auto cause = reactionCrossfade ? candidate.mReaction->mContactId
                    : candidate.mStrike ? candidate.mStrike->mActionId : 0;
                const auto group = reactionCrossfade ? candidate.mReaction->mAnimationGroup
                    : candidate.mStrike ? candidate.mStrike->mAnimationGroup : std::string{};
                const auto time = reactionCrossfade ? candidate.mReaction->mAnimationTime
                    : candidate.mStrike ? candidate.mStrike->mAnimationTime : 0.f;
                if (!cause || outgoing->mContactId != cause
                    || outgoing->mAnimationGroup != group || outgoing->mAnimationTime != time
                    || outgoing->mRetirement.mStartClock)
                    throw std::invalid_argument("native outgoing sequence does not match the replaced owner");
                const auto oldTiming = reactionCrossfade ? std::optional(candidate.mReaction->mSequenceTiming)
                    : candidate.mStrike->mSequenceTiming;
                if (oldTiming)
                {
                    auto expected = *oldTiming;
                    expected.mEasing = false;
                    if (outgoing->mSequenceTiming != expected)
                        throw std::invalid_argument("native outgoing sequence changed existing timing");
                }
                candidate.mRetiringSequences.push_back(*outgoing);
            }
            if (candidate.mStrike && !candidate.mStrike->mContactCommitted
                && candidate.mStrike->mActionId != id)
                reactionCanceledActions.push_back(candidate.mStrike->mActionId);
            candidate.mStrike.reset();
            candidate.mInput = {};
            // Incapacitation clears targeting during the same commit. A
            // prepared reaction must not restore the superseded AI intent.
            if (candidate.mAiIntent && receivingLife && receivingLife->mPhase != ESM4::ActorLifePhase::Alive
                && candidate.mAiIntent->mTarget == victimKey)
                candidate.mAiIntent.reset();
            candidate.mDodge.reset();
            candidate.mReaction = *request;
            if (!firstPerson && candidate.mFirstPerson && candidate.mFirstPerson->mReaction)
                throw std::invalid_argument("native body replacement requires its first-person mirror contract");
            if (firstPerson)
            {
                firstPerson->validate();
                const auto expectedClock = candidate.mFirstPerson ? candidate.mFirstPerson->mClock
                    : animationClock(values.mActor);
                if (values.mOwner != ESM4::ActorValueOwner::Player || !firstPerson->mReaction
                    || (candidate.mFirstPerson && candidate.mFirstPerson->mReaction)
                    || std::bit_cast<std::uint32_t>(firstPerson->mClock) != std::bit_cast<std::uint32_t>(expectedClock))
                    throw std::invalid_argument("invalid or stale native first-person mirror owner/clock");
                const auto& mirror = *firstPerson->mReaction;
                const auto& mirrorTiming = mirror.mSequenceTiming;
                if (mirror.mContactId != id || mirror.mKind != request->mKind || mirror.mAnimationTime != 0
                    || mirror.mStarted || mirror.mInactive || mirror.mRetirement
                    || mirrorTiming.mOffset || mirrorTiming.mEaseStart || mirrorTiming.mLastInput
                    || mirrorTiming.mWeightedTime != 0 || mirrorTiming.mOutputTime != 0
                    || mirrorTiming.mEasing != mirror.mPoseSnapshot.has_value()
                    || (mirrorTiming.mEasing ? mirrorTiming.mEaseEnd <= 0 : mirrorTiming.mEaseEnd != 0))
                    throw std::invalid_argument("native first-person mirror requires fresh direct or captured-pose activation");
                auto held = candidate.mFirstPerson ? candidate.mFirstPerson->mHeldBlocks
                    : std::vector<ESM4::RuntimeHeldBlockSequence>{};
                candidate.mFirstPerson = *firstPerson;
                candidate.mFirstPerson->mHeldBlocks = std::move(held);
            }
            preserveEquipmentHeld(candidate);
            candidate.validate();
            reactionStates.insert_or_assign(values.mActor, std::move(candidate));
            if (!mAnimationClocks.contains(values.mActor)) reactionClocks.emplace(values.mActor, 0.f);
            values.mProcessAction = request->processAction();
        };
        prepareReaction(deltas.mAttackerReaction, deltas.mAttackerRetiringSequence, deltas.mAttackerFirstPerson,
            deltas.mAttackerSlot0Source, deltas.mAttackerFirstPersonSlot0Source,
            attacking, *findActorLife(attackerKey));
        if ((deltas.mVictimReaction || deltas.mVictimFirstPerson || deltas.mVictimRetiringSequence
                || deltas.mVictimSlot0Source || deltas.mVictimFirstPersonSlot0Source) && !receiving)
            throw std::invalid_argument("native missed swing cannot start a victim reaction");
        if (receiving) prepareReaction(deltas.mVictimReaction, deltas.mVictimRetiringSequence,
            deltas.mVictimFirstPerson, deltas.mVictimSlot0Source, deltas.mVictimFirstPersonSlot0Source,
            *receiving, *receivingLife);
        const auto cancelReactionHeld = [&](const auto& request, const auto& sources, const ESM::FormKey& actor) {
            if (!request || (request->mKind != ESM4::MeleeReactionKind::Recoil
                    && request->mKind != ESM4::MeleeReactionKind::Stagger))
            {
                if (!sources.empty()) throw std::invalid_argument("held cancellation requires Recoil or Stagger");
                return;
            }
            const auto staged = reactionStates.find(actor);
            if (staged == reactionStates.end())
                throw std::invalid_argument("held cancellation lost its prepared reaction");
            if (equipmentOwners.contains(actor))
            {
                std::vector<OblivionMeleeSequenceMetadata> residentSources;
                const auto* original = findMeleeState(actor);
                for (const auto& source : sources)
                {
                    const auto matches = [&](const ESM4::RuntimeMeleeState& state) {
                        const auto* view = source.mFirstPerson
                            ? (state.mFirstPerson ? &state.mFirstPerson->mHeldBlocks : nullptr) : &state.mHeldBlocks;
                        return view && std::any_of(view->begin(), view->end(), [&](const auto& held) {
                            return held.resident() && Misc::StringUtils::ciEqual(held.mAnimationGroup, source.mGroup);
                        });
                    };
                    if (matches(staged->second)) residentSources.push_back(source);
                    else
                    {
                        source.validate();
                        if (source.mCycle != ESM4::MeleeSequenceCycle::Loop || !original || !matches(*original))
                            throw std::invalid_argument("unowned equipment/reaction held source");
                    }
                }
                cancelHeldBlockResidents(staged->second, residentSources);
            }
            else cancelHeldBlockResidents(staged->second, sources);
        };
        cancelReactionHeld(deltas.mAttackerReaction, deltas.mAttackerHeldSources, attackerKey);
        cancelReactionHeld(deltas.mVictimReaction, deltas.mVictimHeldSources, victimKey);
        std::optional<PreparedPhysicalContact::Impl::CounterAllocation> counterAllocation;
        if (deltas.mVictimCounterRequested)
        {
            const auto* before = findActorValues(victimKey);
            if (!receiving || before->mProcess != ESM4::ActorValueProcess::Active || !before->mProcessAction
                || (continuation ? before->mProcessAction == ESM4::ProcessAction::Stagger
                                 : before->mProcessAction != ESM4::ProcessAction::Block)
                || findActorLife(victimKey)->mPhase != ESM4::ActorLifePhase::Alive)
                throw std::invalid_argument("native defensive Counter requires an active blocking owner");
            if (deltas.mVictimCounter)
            {
                // Equipment loss may withdraw the old block before Counter
                // acquires slot3. It must not discard the accepted incoming hit.
                const bool equipmentReleasedBlock = equipmentOwners.contains(victimKey)
                    && receiving->mProcessAction == ESM4::ProcessAction::Idle;
                if (receivingLife->mPhase != ESM4::ActorLifePhase::Alive
                    || (continuation ? receiving->mProcessAction == ESM4::ProcessAction::Stagger
                        : receiving->mProcessAction != ESM4::ProcessAction::Block && !equipmentReleasedBlock))
                    throw std::invalid_argument("native Counter cannot survive this contact's incapacitation");
                const auto& request = *deltas.mVictimCounter;
                const bool brokenWeapon = std::any_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(),
                    [&](const auto& change) {
                        return change.mOwner == victim && change.mItem.getType() == ESM::REC_WEAP
                            && change.mBreakDisposition != OblivionWeaponBreakDisposition::None
                            && !(playerGodMode && receiving->mOwner == ESM4::ActorValueOwner::Player);
                    });
                if (brokenWeapon && !request.mBody.mWeaponBase.isNull())
                    throw std::invalid_argument("native Counter retained its broken weapon binding");
                auto candidate = prepareMeleeStrikeState(victimKey, ESM4::MeleeStrikeKind::Counter,
                    request.mBody.mAnimationGroup, 1, request.mBody.mWeaponBase, request);
                counterAllocation.emplace(PreparedPhysicalContact::Impl::CounterAllocation{
                    mActions, mActions, mActionOwners, mActionOwners});
                const auto counterId = counterAllocation->mNext.allocate();
                counterAllocation->mNextOwners.emplace(counterId, victimKey);
                if (const auto* old = findMeleeState(victimKey); old && old->mStrike
                    && isActionPending(old->mStrike->mActionId, victimKey))
                    reactionCanceledActions.push_back(old->mStrike->mActionId);
                candidate.mStrike->mActionId = counterId;
                if (candidate.mFirstPerson && candidate.mFirstPerson->mStrike)
                    candidate.mFirstPerson->mStrike->mActionId = counterId;
                // Retain the equipment transaction's independent slot1 reset
                // or fade rather than resurrecting its pre-break held sources.
                if (const auto staged = reactionStates.find(victimKey); staged != reactionStates.end())
                {
                    candidate.mHeldBlocks = staged->second.mHeldBlocks;
                    if (candidate.mFirstPerson && staged->second.mFirstPerson)
                        candidate.mFirstPerson->mHeldBlocks = staged->second.mFirstPerson->mHeldBlocks;
                }
                candidate.mInput = {};
                candidate.mAiIntent.reset(); // Counter acquires its own target at phase1.
                candidate.validate();
                reactionStates.insert_or_assign(victimKey, std::move(candidate));
                if (!mAnimationClocks.contains(victimKey)) reactionClocks.emplace(victimKey, 0.f);
                receiving->mProcessAction = ESM4::ProcessAction::AttackWindup;
                receiving->validate();
            }
        }
        if (receivingLife && receivingLife->mPhase != ESM4::ActorLifePhase::Alive)
        {
            // Life publication cancels melee ownership. Equipment preparation
            // may already have staged a held release; discard that playback
            // before committing the wear and unequip consequences.
            reactionStates.erase(victimKey);
            reactionClocks.erase(victimKey);
            if (receiving->mProcessAction)
                receiving->mProcessAction = ESM4::ProcessAction::Idle;
        }
        prepareView(attacker, attacking, findActorLife(attackerKey), attackerView);
        if (receiving)
            prepareView(victim, *receiving, &*receivingLife, victimView);
        std::sort(reactionCanceledActions.begin(), reactionCanceledActions.end());
        reactionCanceledActions.erase(std::unique(reactionCanceledActions.begin(), reactionCanceledActions.end()),
            reactionCanceledActions.end());
        auto data = std::make_unique<PreparedPhysicalContact::Impl>();
        if (!mPreparedReleaseIdentity.mValue) mPreparedReleaseIdentity.mValue = std::make_shared<const char>();
        data->mOwner = this;
        data->mIdentity = mPreparedReleaseIdentity.mValue;
        data->mId = id;
        if (!mContactFrameIdentity.mValue) mContactFrameIdentity.mValue = std::make_shared<const char>();
        data->mFrameIdentity = mContactFrameIdentity.mValue;
        data->mRequestsMastery = deltas.mVictimDefaultParalysisPower.has_value()
            || deltas.mVictimPhysicalHit.has_value();
        data->mIsContinuation = bool(continuation);
        if (continuation) data->mContinuation = std::move(continuation);
        data->mAttacker.capture(*this, attacker, attackerKey);
        if (receiving) data->mVictim.emplace().capture(*this, victim, victimKey);
        // A resource prefix may continue once. Already selected consequences
        // and Counter's separate phase1 path must not grant another tail.
        const auto* strike = data->mAttacker.mMelee && data->mAttacker.mMelee->mStrike
            ? &*data->mAttacker.mMelee->mStrike : nullptr;
        // A phased side-power prefix owns the drop before speech, but still
        // needs its one post-speech reaction tail. This does not grant another
        // right to Counter, explicit disarms, or an already selected reaction.
        const bool deferredSideDisarm = deltas.mDeferSidePowerStagger && deltas.mOrdinaryHitArguments
            && strike && (strike->mKind == ESM4::MeleeStrikeKind::LeftPower
                || strike->mKind == ESM4::MeleeStrikeKind::RightPower);
        data->mCanContinue = !data->mIsContinuation && receiving && !deltas.mAttackerReaction
            && !deltas.mVictimReaction && !deltas.mVictimCounterRequested && !deltas.mVictimCounter
            && (deltas.mDisarms.empty() || deferredSideDisarm)
            && (!strike || strike->mKind != ESM4::MeleeStrikeKind::Counter);
        data->mCanPreparePreSpeechParalysis = data->mCanContinue && deltas.mOrdinaryHitArguments
            && strike && strike->mActionId == id && strike->mKind == ESM4::MeleeStrikeKind::ForwardPower;
        data->mCanPreparePreSpeechPhysicalHit = data->mCanContinue && deltas.mOrdinaryHitArguments
            && strike && strike->mActionId == id && strike->mKind == ESM4::MeleeStrikeKind::BackwardPower;
        data->mPhysicalHitGraph = std::move(physicalHitGraph);
        data->mExpectedPhysicalHitGraph = std::move(expectedPhysicalHitGraph);
        for (const auto& [action, owner] : mActionOwners)
            if (owner == attackerKey || (receiving && owner == victimKey))
                data->mOwnedActions.emplace_back(action, owner);
        data->mAttacking = std::move(attacking);
        data->mReceiving = std::move(receiving);
        data->mReceivingLife = std::move(receivingLife);
        if (transition)
        {
            data->mTransition = std::move(transition);
            data->mExpectedTransition.emplace(PreparedLifeTransition{mPendingDeathEvents, mDeathCounts});
            data->mExpectedNextDeath = mNextDeathEvent;
        }
        if (knockback)
        {
            data->mKnockback = std::move(knockback);
            data->mExpectedKnockback = expectedKnockback;
        }
        data->mRandom = deltas.mRandomTransition;
        data->mPlayerTimer = mPlayerBowTimer;
        data->mPlayerView = std::move(playerView);
        data->mAttackerView = std::move(attackerView);
        data->mVictimView = std::move(victimView);
        data->mConditions = std::move(conditions);
        data->mReactionStates = std::move(reactionStates);
        data->mReactionClocks = std::move(reactionClocks);
        data->mReactionCanceledActions = std::move(reactionCanceledActions);
        data->mCounterAllocation = std::move(counterAllocation);
        data->mUnequips = std::move(unequips);
        return std::unique_ptr<PreparedPhysicalContact>(new PreparedPhysicalContact(std::move(data)));
    }

    bool OblivionCombatService::validatePhysicalContact(const PreparedPhysicalContact& contact) const noexcept
    {
        const auto* data = contact.mImpl.get();
        if (!data || data->mCommitted || data->mIdentity.expired() || data->mOwner != this
            || data->mIdentity.lock() != mPreparedReleaseIdentity.mValue
            || (data->mIsContinuation ? (*data->mContinuation || data->mFrameIdentity.expired()
                    || !isActionConsumed(data->mId))
                : !isActionPending(data->mId, data->mAttacker.mValues.mActor))
            || (*data->mPreSpeechMastery
                && (data->mIsPreSpeechMastery || (data->mIsContinuation && data->mRequestsMastery)))
            || !data->mAttacker.valid(*this) || (data->mVictim && !data->mVictim->valid(*this)))
            return false;
        const auto& attackerKey = data->mAttacker.mValues.mActor;
        const auto* victimKey = data->mVictim ? &data->mVictim->mValues.mActor : nullptr;
        if (data->mCounterAllocation && (!mActions.sameState(data->mCounterAllocation->mExpected)
                || mActionOwners != data->mCounterAllocation->mExpectedOwners))
            return false;
        std::size_t owned = 0;
        for (const auto& action : mActionOwners)
            if (action.second == attackerKey || (victimKey && action.second == *victimKey))
            {
                if (owned == data->mOwnedActions.size() || action.first != data->mOwnedActions[owned].first
                    || action.second != data->mOwnedActions[owned].second || !mActions.isPending(action.first)) return false;
                ++owned;
            }
        if (data->mPhysicalHitGraph)
        {
            const auto graph = mGetUpPlayback.find(*victimKey);
            if ((graph != mGetUpPlayback.end()) != data->mExpectedPhysicalHitGraph.has_value()
                || (data->mExpectedPhysicalHitGraph && graph->second != *data->mExpectedPhysicalHitGraph))
                return false;
        }
        if (data->mKnockback)
        {
            const auto found = mActorKnockback.find(*victimKey);
            if ((found != mActorKnockback.end()) != data->mExpectedKnockback.has_value()
                || (data->mExpectedKnockback && found->second != *data->mExpectedKnockback)) return false;
        }
        for (const auto& unequip : data->mUnequips)
            if (!unequip.mPreparation->ownerIsCurrent()
                || !unequip.mInventory->validatePreparedUnequip(*unequip.mPreparation)) return false;
        for (const auto& condition : data->mConditions)
            if ((condition.mApply || condition.mApplyEnchantmentCharge)
                && (!condition.mItem.getCellRef().supportsNativeItemCondition()
                || !condition.mReference.supportsNativeItemCondition())) return false;
        if (owned != data->mOwnedActions.size()
            || ((data->mAttacker.mValues.mOwner == ESM4::ActorValueOwner::Player
                || (data->mVictim && data->mVictim->mValues.mOwner == ESM4::ActorValueOwner::Player))
                && mPlayerBowTimer != data->mPlayerTimer)
            || (data->mRandom && mCombatRngState != data->mRandom->mExpectedState)
            || (data->mExpectedTransition && (mNextDeathEvent != data->mExpectedNextDeath
                || mPendingDeathEvents != data->mExpectedTransition->mEvents
                || mDeathCounts != data->mExpectedTransition->mCounts))) return false;
        return true;
    }

    bool OblivionCombatService::commitPhysicalContact(PreparedPhysicalContact& contact) noexcept
    {
        using std::swap;
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorValues>);
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorLife>);
        static_assert(std::is_nothrow_swappable_v<ESM4::TimedKnockbackState>);
        if (!validatePhysicalContact(contact)) return false;
        auto& data = *contact.mImpl;
        const auto& attackerKey = data.mAttacker.mValues.mActor;
        const auto* victimKey = data.mVictim ? &data.mVictim->mValues.mActor : nullptr;
        if (data.mCounterAllocation)
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::ActionLedger>);
            swap(mActions, data.mCounterAllocation->mNext);
            mActionOwners.swap(data.mCounterAllocation->mNextOwners);
        }
        for (auto& condition : data.mConditions)
        {
            if (condition.mApplyPoison)
                condition.mItem.getCellRef().swapNativeWeaponPoison(condition.mPoison);
            if (condition.mApply) condition.mItem.getCellRef().swapNativeItemCondition(condition.mReference);
            if (condition.mApplyEnchantmentCharge)
                condition.mItem.getCellRef().swapNativeEnchantmentCharge(condition.mReference);
        }
        for (auto& unequip : data.mUnequips)
            if (!unequip.mInventory->commitPreparedUnequip(*unequip.mPreparation)) std::terminate();
        if (data.mRandom) mCombatRngState = data.mRandom->mNextState;
        if (data.mKnockback && !data.mKnockback->empty())
        {
            const auto next = data.mKnockback->begin();
            const auto found = mActorKnockback.find(next->first);
            if (found == mActorKnockback.end()) mActorKnockback.insert(data.mKnockback->extract(next));
            else std::swap(found->second, next->second);
        }
        if (data.mPhysicalHitGraph)
        {
            const auto next = data.mPhysicalHitGraph->begin();
            const auto found = mGetUpPlayback.find(next->first);
            if (found == mGetUpPlayback.end()) mGetUpPlayback.insert(data.mPhysicalHitGraph->extract(next));
            else
            {
                static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeGetUpPlayback>);
                swap(found->second, next->second);
            }
        }
        std::swap(mActorValues.find(attackerKey)->second, data.mAttacking);
        if (victimKey)
        {
            std::swap(mActorValues.find(*victimKey)->second, *data.mReceiving);
            std::swap(mActorLife.find(*victimKey)->second, *data.mReceivingLife);
            if (findActorLife(*victimKey)->mPhase != ESM4::ActorLifePhase::Alive) cancelActorActions(*victimKey);
            if (findActorLife(*victimKey)->mPhase == ESM4::ActorLifePhase::Dead) stopCombat(*victimKey);
        }
        for (const auto canceled : data.mReactionCanceledActions)
        {
            mActions.consume(canceled);
            mActionOwners.erase(canceled);
        }
        while (!data.mReactionStates.empty())
        {
            const auto next = data.mReactionStates.begin();
            mSpellCasts.erase(next->first);
            const auto found = mMeleeStates.find(next->first);
            if (found == mMeleeStates.end()) mMeleeStates.insert(data.mReactionStates.extract(next));
            else
            {
                static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
                std::swap(found->second, next->second);
                data.mReactionStates.erase(next);
            }
        }
        while (!data.mReactionClocks.empty())
            mAnimationClocks.insert(data.mReactionClocks.extract(data.mReactionClocks.begin()));
        if (data.mIsPreSpeechMastery) *data.mPreSpeechMastery = true;
        else if (data.mIsContinuation) *data.mContinuation = true;
        else consumeContactAction(data.mId, attackerKey);
        if (data.mTransition)
        {
            mPendingDeathEvents.swap(data.mTransition->mEvents);
            mDeathCounts.swap(data.mTransition->mCounts);
            if (findActorLife(*victimKey)->mPhase == ESM4::ActorLifePhase::Dead) ++mNextDeathEvent;
        }
        data.mCommitted = true;
        if (data.mPlayerView) data.mPlayerView->commit();
        if (data.mAttackerView) data.mAttackerView->commit();
        if (data.mVictimView) data.mVictimView->commit();
        return true;
    }

    bool OblivionCombatService::commitPhysicalContact(std::uint64_t id,
        const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
        const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
        bool victimEssential, const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode)
    {
        auto prepared = preparePhysicalContact(id, attacker, victim, deltas, player, victimEssential,
            recovery, playerBase, playerGodMode);
        return prepared && commitPhysicalContact(*prepared);
    }

    bool OblivionCombatService::beginBlockingDodge(const ESM::FormKey& actor,
        ESM4::RuntimeBlockingDodge dodge, const ESM4::CombatMasterySettings& mastery,
        std::span<const OblivionMeleeSequenceMetadata> heldSources)
    {
        const auto values = mActorValues.find(actor);
        const auto* life = findActorLife(actor);
        const auto found = mMeleeStates.find(actor);
        if (values == mActorValues.end() || values->second.mOwner != ESM4::ActorValueOwner::Player
            || values->second.mProcess != ESM4::ActorValueProcess::Active
            || values->second.mProcessAction != ESM4::ProcessAction::Block
            || values->second.mProcessKnockedState != ESM4::Knocked::Upright || !life
            || life->mPhase != ESM4::ActorLifePhase::Alive || mBowStates.contains(actor) || mSpellCasts.contains(actor)
            || getProcessParalysis(actor) != 0
            || (found != mMeleeStates.end()
                && (found->second.mDodge || found->second.mStrike || found->second.mReaction
                    || (found->second.mFirstPerson
                        && (found->second.mFirstPerson->mStrike || found->second.mFirstPerson->mReaction)))))
            return false;
        if (!ESM4::blockingDodgeAllowed({getPlayerBaseValue(ESM4::AV::Acrobatics), dodge.mNativeGroup,
                true, false, false, true, true}, mastery)) return false;
        dodge.mActionId = 1; // Validate resources before allocating an identity.
        dodge.validate();
        if (dodge.mBody.mTime != dodge.mBody.mBegin
            || (dodge.mFirstPerson && dodge.mFirstPerson->mTime != dodge.mFirstPerson->mBegin))
            throw std::invalid_argument("new blocking dodge must start at its first sample");
        auto candidate = found == mMeleeStates.end() ? ESM4::RuntimeMeleeState{} : found->second;
        cancelHeldBlockResidents(candidate, heldSources);
        candidate.mInput = {};
        candidate.mPassiveSequence.reset();
        if (candidate.mFirstPerson) candidate.mFirstPerson->mPassiveSequence.reset();
        if (dodge.mFirstPerson && !candidate.mFirstPerson)
        {
            candidate.mFirstPerson.emplace();
            candidate.mFirstPerson->mClock = animationClock(actor);
        }
        candidate.mDodge = std::move(dodge);
        candidate.validate();
        decltype(mMeleeStates) staged;
        staged.emplace(actor, std::move(candidate));
        auto node = staged.extract(staged.begin());
        decltype(mAnimationClocks) clocks;
        if (!mAnimationClocks.contains(actor)) clocks.emplace(actor, 0.f);
        const auto id = allocateAction(actor);
        consumeAction(id, actor); // No contact, pending effect or RNG draw.
        node.mapped().mDodge->mActionId = id;
        if (found == mMeleeStates.end()) mMeleeStates.insert(std::move(node));
        else std::swap(found->second, node.mapped());
        if (!clocks.empty()) mAnimationClocks.insert(clocks.extract(clocks.begin()));
        values->second.mProcessAction = ESM4::ProcessAction::BlockingDodge;
        return true;
    }

    bool OblivionCombatService::activateHeldBlock(const ESM::FormKey& actor, bool firstPersonActive,
        const std::optional<OblivionHeldBlockActivation>& body,
        const std::optional<OblivionHeldBlockActivation>& first)
    {
        const auto values = mActorValues.find(actor);
        const auto* life = findActorLife(actor);
        const auto found = mMeleeStates.find(actor);
        const auto* previous = found == mMeleeStates.end() ? nullptr : &found->second;
        if (values == mActorValues.end() || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->second.mProcess != ESM4::ActorValueProcess::Active
            || values->second.mProcessKnockedState != ESM4::Knocked::Upright
            || values->second.mProcessAction != ESM4::ProcessAction::Idle
            || (previous
                && (previous->mStrike || previous->mReaction
                    || (previous->mFirstPerson
                        && (previous->mFirstPerson->mStrike || previous->mFirstPerson->mReaction))))
            || mBowStates.contains(actor) || mSpellCasts.contains(actor) || getProcessParalysis(actor) != 0)
            return false;
        const bool player = values->second.mOwner == ESM4::ActorValueOwner::Player;
        if (player ? (!first || (firstPersonActive ? body.has_value() : !body))
                   : (firstPersonActive || first || !body || (previous && previous->mFirstPerson)))
            return false;
        if (body) body->validate();
        if (first) first->validate();
        const auto sameClock = [](float a, float b) { return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b); };
        const float clock = animationClock(actor);
        if ((body && !sameClock(body->mSource.mClock, clock))
            || (first && previous && previous->mFirstPerson
                && !sameClock(first->mSource.mClock, previous->mFirstPerson->mClock)))
            throw std::invalid_argument("held-block activation lost its view clock");
        if (body && first && ESM4::nativeHeldBlockSequenceGroup(body->mSource.mSequenceName, body->mSource.mGroup)
                != ESM4::nativeHeldBlockSequenceGroup(first->mSource.mSequenceName, first->mSource.mGroup))
            throw std::invalid_argument("held-block activation has mismatched Player group identities");
        auto next = previous ? *previous : ESM4::RuntimeMeleeState{};
        if (player && !next.mFirstPerson)
            next.mFirstPerson = ESM4::RuntimeFirstPersonMeleeState{first->mSource.mClock, {}};
        if (residentHeldBlock(next) != next.mHeldBlocks.end()
            || (next.mFirstPerson && residentHeldBlock(*next.mFirstPerson) != next.mFirstPerson->mHeldBlocks.end()))
            return false;
        const auto activate = [&](auto& view, const auto& request) {
            if (!request) return;
            const auto& source = request->mSource;
            auto current = std::find_if(view.mHeldBlocks.begin(), view.mHeldBlocks.end(),
                [&](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mAnimationGroup, source.mGroup); });
            ESM4::RuntimeHeldBlockSequence held;
            if (current != view.mHeldBlocks.end()) held = *current;
            else
            {
                held.mAnimationGroup = source.mGroup;
                held.mAnimationTime = source.mAnimationTime;
                auto legacy = std::find_if(view.mRetiringSequences.begin(), view.mRetiringSequences.end(),
                    [&](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mAnimationGroup, source.mGroup); });
                if (legacy != view.mRetiringSequences.end())
                {
                    if (!isActionConsumed(legacy->mContactId))
                        throw std::invalid_argument("held-block cache has a replaying legacy cause");
                    held.mAnimationTime = legacy->mAnimationTime;
                    held.mSequenceTiming = legacy->mSequenceTiming;
                    held.mRetirement = legacy->mRetirement;
                    view.mRetiringSequences.erase(legacy);
                }
            }
            if (held.mRetirement)
            {
                held.mSequenceTiming.mEaseStart = held.mRetirement->mStartClock;
                held.mSequenceTiming.mEaseEnd = held.mRetirement->mStartClock
                    ? *held.mRetirement->mStartClock + held.mRetirement->mDuration
                    : held.mRetirement->mDuration;
            }
            // Cache reuse keeps lastInput/weighted/output. A clock reset is
            // not a reset of those values, including a legacy adopted bias.
            held.mInactive = false;
            held.mRetirement.reset();
            held.mPoseSnapshot = request->mPose;
            held.mSequenceTiming.mEasing = request->mPose.has_value();
            if (request->mPose)
            {
                held.mSequenceTiming.mOffset = source.mBegin;
                held.mSequenceTiming.mEaseStart.reset();
                held.mSequenceTiming.mEaseEnd = request->mDuration;
            }
            else held.mSequenceTiming.mOffset.reset();
            held.validate();
            if (current == view.mHeldBlocks.end()) view.mHeldBlocks.push_back(std::move(held));
            else *current = std::move(held);
        };
        activate(next, body);
        if (player) activate(*next.mFirstPerson, first);
        next.mInput = {};
        next.mAiIntent.reset();
        next.validate();
        decltype(mMeleeStates) states;
        states.emplace(actor, std::move(next));
        auto stateNode = states.extract(states.begin());
        decltype(mAnimationClocks) clocks;
        if (!mAnimationClocks.contains(actor)) clocks.emplace(actor, clock);
        // Node publication and swaps cannot allocate; all resource/state
        // preparation precedes the process action transition.
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        if (previous) std::swap(found->second, stateNode.mapped());
        else mMeleeStates.insert(std::move(stateNode));
        if (!clocks.empty()) mAnimationClocks.insert(clocks.extract(clocks.begin()));
        values->second.mProcessAction = ESM4::ProcessAction::Block;
        return true;
    }

    bool OblivionCombatService::cancelResidentHeldBlocks(const ESM::FormKey& actor,
        std::span<const OblivionMeleeSequenceMetadata> sources)
    {
        const auto found = mMeleeStates.find(actor);
        auto next = found == mMeleeStates.end() ? ESM4::RuntimeMeleeState{} : found->second;
        if (!cancelHeldBlockResidents(next, sources)) return false;
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        std::swap(found->second, next);
        return true;
    }

    bool OblivionCombatService::releaseHeldBlock(const ESM::FormKey& actor, bool firstPersonActive,
        float duration, std::span<const OblivionMeleeSequenceMetadata> sources)
    {
        const auto found = mMeleeStates.find(actor);
        const auto values = mActorValues.find(actor);
        const auto* life = findActorLife(actor);
        if (found == mMeleeStates.end() || values == mActorValues.end() || !life
            || life->mPhase != ESM4::ActorLifePhase::Alive || values->second.mProcess != ESM4::ActorValueProcess::Active
            || values->second.mProcessAction != ESM4::ProcessAction::Block || !mAnimationClocks.contains(actor))
            return false;
        const bool player = values->second.mOwner == ESM4::ActorValueOwner::Player;
        const auto& state = found->second;
        const auto canDetach = [&](const auto& view) {
            return (!view.mStrike || (view.mStrike->mKind == ESM4::MeleeStrikeKind::Counter
                    && view.mStrike->mContactCommitted && isActionConsumed(view.mStrike->mActionId)))
                && (!view.mReaction || (view.mReaction->mKind == ESM4::MeleeReactionKind::BlockHit
                    && isActionConsumed(view.mReaction->mContactId)));
        };
        if (!canDetach(state) || (state.mFirstPerson && !canDetach(*state.mFirstPerson))) return false;
        auto next = state;
        if (!releaseHeldBlockResidents(next, player, firstPersonActive, duration, sources)) return false;
        const auto detach = [&](auto& view) {
            if (view.mStrike)
            {
                const auto& strike = *view.mStrike;
                if (!strike.mInactive)
                {
                    if (strike.mRetirement)
                        view.mRetiringSequences.push_back({strike.mActionId, strike.mAnimationGroup,
                            strike.mAnimationTime, *strike.mSequenceTiming, *strike.mRetirement});
                    else view.mPassiveSequence = ESM4::RuntimePassiveMeleeSequence{strike};
                }
                view.mStrike.reset();
            }
            if (view.mReaction)
            {
                const auto& reaction = *view.mReaction;
                if (!reaction.mInactive)
                {
                    if (reaction.mRetirement)
                        view.mRetiringSequences.push_back({reaction.mContactId, reaction.mAnimationGroup,
                            reaction.mAnimationTime, reaction.mSequenceTiming, *reaction.mRetirement});
                    else view.mPassiveSequence = ESM4::RuntimePassiveMeleeSequence{reaction};
                }
                view.mReaction.reset();
            }
        };
        detach(next);
        if (next.mFirstPerson) detach(*next.mFirstPerson);
        next.mInput = {};
        next.mAiIntent.reset();
        next.validate();
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        std::swap(found->second, next);
        values->second.mProcessAction = ESM4::ProcessAction::Idle;
        return true;
    }

    bool OblivionCombatService::releaseCounterBlock(const ESM::FormKey& actor, bool firstPersonActive,
        const std::optional<ESM4::RuntimeRetiringMeleeSequence>& bodyHeld,
        const std::optional<ESM4::RuntimeRetiringMeleeSequence>& firstHeld)
    {
        const auto found = mMeleeStates.find(actor);
        const auto values = mActorValues.find(actor);
        const auto* life = findActorLife(actor);
        const auto clock = mAnimationClocks.find(actor);
        if (found == mMeleeStates.end() || values == mActorValues.end() || !life
            || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->second.mProcess != ESM4::ActorValueProcess::Active
            || values->second.mProcessAction != ESM4::ProcessAction::Block || clock == mAnimationClocks.end())
            return false;
        const auto& state = found->second;
        if (!state.mStrike || state.mStrike->mKind != ESM4::MeleeStrikeKind::Counter
            || !state.mStrike->mContactCommitted || !isActionConsumed(state.mStrike->mActionId)
            || state.mReaction || state.mPassiveSequence)
            return false;
        const auto cause = state.mStrike->mActionId;
        const bool player = values->second.mOwner == ESM4::ActorValueOwner::Player;
        if (player)
        {
            if (!state.mFirstPerson || !state.mFirstPerson->mStrike
                || state.mFirstPerson->mStrike->mKind != ESM4::MeleeStrikeKind::Counter
                || state.mFirstPerson->mStrike->mActionId != cause
                || !state.mFirstPerson->mStrike->mContactCommitted
                || state.mFirstPerson->mReaction || state.mFirstPerson->mPassiveSequence
                || !firstHeld || (firstPersonActive ? bodyHeld.has_value() : !bodyHeld))
                return false;
        }
        else if (firstPersonActive || firstHeld || state.mFirstPerson || !bodyHeld)
            return false;
        const auto validateHeld = [&](const auto& held, float viewClock) {
            if (!held) return;
            held->validate();
            const auto& timing = held->mSequenceTiming;
            if (held->mContactId != cause || held->mRetirement.mStartClock
                || !timing.mOffset || !timing.mLastInput || timing.mEasing
                || std::bit_cast<std::uint32_t>(*timing.mOffset)
                    != std::bit_cast<std::uint32_t>(ESM4::initialMeleeSequenceOffset(viewClock))
                || *timing.mLastInput != 0.f)
                throw std::invalid_argument("Counter block release requires a fresh clock-stamped held source");
        };
        validateHeld(bodyHeld, clock->second);
        if (player) validateHeld(firstHeld, state.mFirstPerson->mClock);
        if (bodyHeld && firstHeld
            && bodyHeld->mRetirement.mDuration != firstHeld->mRetirement.mDuration)
            throw std::invalid_argument("Counter block release requires the active view's shared duration");

        // Prepare every allocation and invariant before changing posture.
        // Counter contact/ledger/RNG have already committed and are untouched.
        auto next = state;
        const auto appendHeld = [](auto& retiring, const auto& held) {
            if (!held) return;
            if (std::any_of(retiring.begin(), retiring.end(), [&](const auto& old) {
                    return old.mAnimationGroup == held->mAnimationGroup;
                }))
                throw std::invalid_argument("Counter block release has an ambiguous held cache source");
            retiring.push_back(*held);
        };
        appendHeld(next.mRetiringSequences, bodyHeld);
        if (player) appendHeld(next.mFirstPerson->mRetiringSequences, firstHeld);
        const auto detach = [&](auto& strike, auto& passive, auto& retiring) {
            if (!strike->mInactive)
            {
                if (strike->mRetirement)
                    retiring.push_back(ESM4::RuntimeRetiringMeleeSequence{cause, strike->mAnimationGroup,
                        strike->mAnimationTime, *strike->mSequenceTiming, *strike->mRetirement});
                else
                    passive = ESM4::RuntimePassiveMeleeSequence{*strike};
            }
            strike.reset();
        };
        detach(next.mStrike, next.mPassiveSequence, next.mRetiringSequences);
        if (player)
            detach(next.mFirstPerson->mStrike, next.mFirstPerson->mPassiveSequence,
                next.mFirstPerson->mRetiringSequences);
        next.mInput = {};
        next.mAiIntent.reset();
        next.validate();
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        std::swap(found->second, next);
        values->second.mProcessAction = ESM4::ProcessAction::Idle;
        return true;
    }

    void OblivionCombatService::markLethalSoulTrap(const ESM::FormKey& actor)
    {
        // The physical hit commits before its on-strike enchantment. Tag only
        // the corresponding pending kill, including when a spell also trapped it.
        const auto* life = findActorLife(actor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Dead || life->mKiller != ESM::FormKey::dynamic("player", 1))
            return;
        for (auto it = mPendingDeathEvents.rbegin(); it != mPendingDeathEvents.rend(); ++it)
            if (it->mActor == actor && it->mKiller == life->mKiller)
            {
                it->mSoulTrapped = true;
                return;
            }
    }

    std::optional<ESM4::RuntimeActorDeathEvent> OblivionCombatService::takeNextDeathEvent()
    {
        if (mPendingDeathEvents.empty())
            return std::nullopt;
        static_assert(std::is_nothrow_move_constructible_v<ESM4::RuntimeActorDeathEvent>);
        auto event = std::move(mPendingDeathEvents.front());
        mPendingDeathEvents.pop_front();
        return event;
    }

    std::optional<ESM4::RuntimeGetUpIdle> OblivionCombatService::getUpIdle(const ESM::FormKey& actor) const
    {
        const auto found = mGetUpIdles.find(actor);
        return found == mGetUpIdles.end() ? std::nullopt : std::optional(found->second);
    }

    std::optional<ESM4::RuntimeGetUpPlayback> OblivionCombatService::getUpPlayback(const ESM::FormKey& actor) const
    {
        const auto found = mGetUpPlayback.find(actor);
        return found == mGetUpPlayback.end() ? std::nullopt : std::optional(found->second);
    }

    struct OblivionCombatService::PreparedGetUpIdle::Impl
    {
        OblivionCombatService* mOwner;
        std::weak_ptr<const char> mIdentity;
        ESM::FormKey mActor;
        ESM4::RuntimeActorValues mValues;
        ESM4::RuntimeActorLife mLife;
        std::optional<ESM4::RuntimeGetUpIdle> mExpected;
        std::map<ESM::FormKey, ESM4::RuntimeGetUpIdle> mNext;
        OblivionCombatRandomTransition mRandom;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedGetUpIdle::PreparedGetUpIdle(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedGetUpIdle::~PreparedGetUpIdle() = default;
    bool OblivionCombatService::PreparedGetUpIdle::isValid() const noexcept
    { return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->validateGetUpIdle(*this); }
    bool OblivionCombatService::PreparedGetUpIdle::commit() noexcept
    { return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->commitGetUpIdle(*this); }

    std::unique_ptr<OblivionCombatService::PreparedGetUpIdle> OblivionCombatService::prepareGetUpIdle(
        const ESM::FormKey& actor, const ESM4::RuntimeGetUpIdle& idle,
        const OblivionCombatRandomTransition& random)
    {
        idle.validate();
        // This resource-only transaction cannot perform the ordered retire/
        // destroy/cache effects needed to replace an existing request graph.
        if (mGetUpPlayback.contains(actor))
            throw std::invalid_argument("GetUp resource-only preparation cannot replace an owned request graph");
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || values->mBase != idle.mBase || life->mBase != idle.mBase
            || life->mPhase == ESM4::ActorLifePhase::Dead || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Incapacitated || ESM4::runtimeReferenceKey(actor) != actor
            || ESM::FormKey::deserialize(actor.serialize()) != actor)
            throw std::invalid_argument("GetUp IDLE preparation requires its nonterminal raw3 actor");
        if (random.mExpectedState != mCombatRngState) return {};
        auto next = random.mExpectedState;
        for (unsigned i = 0; i < random.mDraws; ++i) next = ESM4::combatRandomDraw(next).mNextState;
        if (next != random.mNextState)
            throw std::invalid_argument("GetUp IDLE random transition does not match CRT draws");
        auto data = std::make_unique<PreparedGetUpIdle::Impl>();
        data->mOwner = this; data->mActor = actor; data->mValues = *values; data->mLife = *life;
        data->mExpected = getUpIdle(actor); data->mNext.emplace(actor, idle); data->mRandom = random;
        if (!mPreparedGetUpIdentity.mValue) mPreparedGetUpIdentity.mValue = std::make_shared<const char>();
        data->mIdentity = mPreparedGetUpIdentity.mValue;
        return std::unique_ptr<PreparedGetUpIdle>(new PreparedGetUpIdle(std::move(data)));
    }

    bool OblivionCombatService::validateGetUpIdle(const PreparedGetUpIdle& update) const noexcept
    {
        const auto* data = update.mImpl.get();
        if (!data || data->mOwner != this || data->mCommitted || data->mIdentity.expired()
            || data->mIdentity.lock() != mPreparedGetUpIdentity.mValue
            || mCombatRngState != data->mRandom.mExpectedState) return false;
        const auto* values = findActorValues(data->mActor);
        const auto* life = findActorLife(data->mActor);
        const auto found = mGetUpIdles.find(data->mActor);
        return values && life && *values == data->mValues && *life == data->mLife
            && (data->mExpected ? found != mGetUpIdles.end() && found->second == *data->mExpected
                               : found == mGetUpIdles.end());
    }

    bool OblivionCombatService::commitGetUpIdle(PreparedGetUpIdle& update) noexcept
    {
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeGetUpIdle>);
        if (!validateGetUpIdle(update)) return false;
        auto& data = *update.mImpl;
        const auto found = mGetUpIdles.find(data.mActor);
        if (found == mGetUpIdles.end()) mGetUpIdles.insert(data.mNext.extract(data.mNext.begin()));
        else std::swap(found->second, data.mNext.begin()->second);
        mActorValues.find(data.mActor)->second.mProcessKnockedState = ESM4::Knocked::GetUpPending;
        mCombatRngState = data.mRandom.mNextState;
        data.mCommitted = true;
        mPreparedGetUpIdentity.mValue.reset();
        return true;
    }

    struct OblivionCombatService::PreparedGetUpPlayback::Data
    {
        OblivionCombatService* mOwner;
        std::weak_ptr<const char> mIdentity;
        ESM::FormKey mActor;
        ESM4::RuntimeActorValues mValues;
        ESM4::RuntimeActorLife mLife;
        std::optional<ESM4::RuntimeGetUpIdle> mExpectedIdle;
        std::optional<ESM4::RuntimeGetUpPlayback> mExpectedGraph;
        std::optional<ESM4::RuntimeMeleeState> mExpectedMelee;
        std::optional<float> mExpectedClock;
        GetUpPlaybackUpdate mUpdate;
        std::map<ESM::FormKey, ESM4::RuntimeGetUpPlayback> mGraph;
        std::map<ESM::FormKey, ESM4::RuntimeGetUpIdle> mIdle;
        std::map<ESM::FormKey, float> mClock;
        std::unique_ptr<PreparedMeleeReactionFrame> mMelee;
        std::optional<ESM4::RuntimeBowState> mExpectedBow;
        std::optional<ESM4::ActionLedger> mExpectedActions, mNextActions;
        std::map<std::uint64_t, ESM::FormKey> mExpectedActionOwners, mNextActionOwners;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedGetUpPlayback::PreparedGetUpPlayback(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    OblivionCombatService::PreparedGetUpPlayback::~PreparedGetUpPlayback() = default;

    bool OblivionCombatService::PreparedGetUpPlayback::isValid() const noexcept
    {
        if (!mData || mData->mCommitted || mData->mIdentity.expired()) return false;
        const auto& data = *mData;
        const auto& owner = *data.mOwner;
        if (data.mIdentity.lock() != owner.mPreparedGetUpIdentity.mValue
            || owner.mCombatRngState != data.mUpdate.mRandom.mExpectedState) return false;
        const auto* values = owner.findActorValues(data.mActor);
        const auto* life = owner.findActorLife(data.mActor);
        if (!values || !life || *values != data.mValues || *life != data.mLife) return false;
        const auto matches = [&](const auto& map, const auto& expected) {
            const auto found = map.find(data.mActor);
            return expected ? found != map.end() && found->second == *expected : found == map.end();
        };
        if (!matches(owner.mGetUpIdles, data.mExpectedIdle)
            || !matches(owner.mGetUpPlayback, data.mExpectedGraph)
            || !matches(owner.mMeleeStates, data.mExpectedMelee)) return false;
        if (data.mUpdate.mResetCombat
            && (!matches(owner.mBowStates, data.mExpectedBow)
                || !owner.mActions.sameState(*data.mExpectedActions)
                || owner.mActionOwners != data.mExpectedActionOwners)) return false;
        const auto clock = owner.mAnimationClocks.find(data.mActor);
        if (data.mExpectedClock ? clock == owner.mAnimationClocks.end()
                || std::bit_cast<std::uint32_t>(clock->second)
                    != std::bit_cast<std::uint32_t>(*data.mExpectedClock)
                               : clock != owner.mAnimationClocks.end()) return false;
        return !data.mMelee || data.mMelee->isValid();
    }

    const ESM4::RuntimeGetUpPlayback& OblivionCombatService::PreparedGetUpPlayback::state() const
    {
        if (!isValid()) throw std::invalid_argument("stale GetUp playback candidate");
        return mData->mGraph.begin()->second;
    }

    std::unique_ptr<OblivionCombatService::PreparedGetUpPlayback> OblivionCombatService::prepareGetUpPlayback(
        const ESM::FormKey& actor, GetUpPlaybackUpdate update, std::unique_ptr<PreparedMeleeReactionFrame> melee)
    {
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || values->mBase != life->mBase
            || ESM4::runtimeReferenceKey(actor) != actor
            || ESM::FormKey::deserialize(actor.serialize()) != actor)
            throw std::invalid_argument("GetUp playback requires native actor authority");
        if ((update.mKnockedState && (*update.mKnockedState < 0 || *update.mKnockedState > ESM4::Knocked::GetUpPlaying))
            || (update.mClock
                && (!std::isfinite(*update.mClock) || *update.mClock < 0
                    || *update.mClock > ESM4::ActorClockLimitSeconds)))
            throw std::invalid_argument("invalid GetUp playback process byte or clock");
        const auto oldPhysical = mGetUpPlayback.find(actor);
        std::optional<ESM4::ActionLedger> scriptedActions;
        if (update.mScriptedPush)
        {
            if (!update.mResetCombat || update.mKnockedState != ESM4::Knocked::HitEntry || update.mPlayback.mPhysicalHit
                || (oldPhysical != mGetUpPlayback.end() && oldPhysical->second.mPhysicalHit)
                || values->mProcess != ESM4::ActorValueProcess::Active
                || values->mProcessKnockedState != ESM4::Knocked::Upright
                || life->mPhase != ESM4::ActorLifePhase::Alive)
                throw std::invalid_argument("scripted push requires a standing native actor");

            scriptedActions = mActions;
            const auto id = scriptedActions->allocate();
            scriptedActions->consume(id);
            const auto& push = *update.mScriptedPush;
            update.mPlayback.mPhysicalHit
                = ESM4::RuntimePhysicalHit{ id, push.mSourcePosition, push.mForce, push.mStartedHour, false };
        }
        if (update.mKnockedState == ESM4::Knocked::Upright) update.mPlayback.mPhysicalHit.reset();
        update.mPlayback.validate(update.mClock);
        if (oldPhysical != mGetUpPlayback.end() && oldPhysical->second.mPhysicalHit
            && !update.mPlayback.mPhysicalHit && update.mKnockedState != ESM4::Knocked::Upright)
            throw std::invalid_argument("physical hit ownership ends with its process recovery");
        if (update.mPlayback.mPhysicalHit && !scriptedActions)
        {
            if (oldPhysical == mGetUpPlayback.end() || !oldPhysical->second.mPhysicalHit)
                throw std::invalid_argument("physical hit must originate in its owned contact");
            const auto& before = *oldPhysical->second.mPhysicalHit;
            const auto& after = *update.mPlayback.mPhysicalHit;
            auto expected = before; expected.mApplied = after.mApplied;
            if (after != expected || (before.mApplied && !after.mApplied) || !isActionConsumed(after.mCauseAction)
                || !update.mKnockedState
                || (*update.mKnockedState != ESM4::Knocked::HitDown && *update.mKnockedState != ESM4::Knocked::HitEntry
                    && *update.mKnockedState != ESM4::Knocked::Incapacitated
                    && *update.mKnockedState != ESM4::Knocked::GetUpPending
                    && *update.mKnockedState != ESM4::Knocked::GetUpPlaying)
                || (!after.mApplied && *update.mKnockedState != ESM4::Knocked::HitEntry))
                throw std::invalid_argument("physical hit frame cannot replace or replay its contact");
        }
        const auto& requests = update.mPlayback.mRequests;
        const bool hasRequests = requests.mPrimary || requests.mSecondary || requests.mRetired[0] || requests.mRetired[1];
        if (values->mProcess == ESM4::ActorValueProcess::Low
            ? update.mKnockedState || update.mAction || update.mIdle || hasRequests
                || !update.mPlayback.mResources.empty() || !update.mPlayback.mSequences.empty()
                || update.mPlayback.mPhysicalHit
            : !update.mKnockedState || !update.mAction)
            throw std::invalid_argument("GetUp playback has incompatible native process ownership");
        auto nextValues = *values;
        nextValues.mProcessKnockedState = update.mKnockedState;
        nextValues.mProcessAction = update.mAction;
        nextValues.validate();
        for (const auto& [id, resource] : update.mPlayback.mResources)
            if (resource.mBase != values->mBase)
                throw std::invalid_argument("GetUp playback resource belongs to another actor base");
        for (const auto& [id, pending] : update.mPlayback.mPendingRequests)
            if (pending.mBase != values->mBase)
                throw std::invalid_argument("Pending GetUp request belongs to another actor base");
        if (update.mIdle)
        {
            update.mIdle->validate();
            if (update.mIdle->mBase != values->mBase)
                throw std::invalid_argument("GetUp playback selection belongs to another actor base");
        }
        if (update.mRandom.mExpectedState != mCombatRngState) return {};
        auto random = update.mRandom.mExpectedState;
        for (unsigned i = 0; i < update.mRandom.mDraws; ++i) random = ESM4::combatRandomDraw(random).mNextState;
        if (random != update.mRandom.mNextState)
            throw std::invalid_argument("GetUp playback CRT transition differs from its draw count");
        auto data = std::make_unique<PreparedGetUpPlayback::Data>();
        data->mOwner = this; data->mActor = actor; data->mValues = *values; data->mLife = *life;
        data->mExpectedIdle = getUpIdle(actor); data->mExpectedGraph = getUpPlayback(actor);
        if (const auto* state = findMeleeState(actor)) data->mExpectedMelee = *state;
        if (const auto clock = mAnimationClocks.find(actor); clock != mAnimationClocks.end())
            data->mExpectedClock = clock->second;
        if (data->mExpectedClock && update.mClock && *update.mClock < *data->mExpectedClock)
            throw std::invalid_argument("GetUp playback cannot rewind the actor clock");
        if (data->mExpectedGraph)
        {
            const auto& old = *data->mExpectedGraph;
            if (update.mPlayback.mNextIdentity < old.mNextIdentity)
                throw std::invalid_argument("GetUp playback allocation frontier moved backwards");
            const auto identities = [](const auto& graph) {
                std::map<std::uint64_t, unsigned> result;
                for (const auto& [id, resource] : graph.mResources) result.emplace(id, 0);
                for (const auto& [id, sequence] : graph.mSequences) result.emplace(id, 1);
                for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                         &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                    if (*slot) result.emplace((*slot)->mIdentity, 2);
                return result;
            };
            const auto previous = identities(old);
            for (const auto& [id, kind] : identities(update.mPlayback))
            {
                const auto found = previous.find(id);
                if (found == previous.end() ? id < old.mNextIdentity : found->second != kind)
                    throw std::invalid_argument("GetUp playback reused an issued identity");
            }
            for (const auto& [id, resource] : update.mPlayback.mResources)
                if (const auto found = old.mResources.find(id); found != old.mResources.end()
                    && resource != found->second)
                    throw std::invalid_argument("GetUp playback changed retained resource provenance");
            for (const auto& [id, sequence] : update.mPlayback.mSequences)
                if (const auto found = old.mSequences.find(id); found != old.mSequences.end()
                    && sequence.mResource != found->second.mResource)
                    throw std::invalid_argument("GetUp playback retargeted an existing NI identity");
            const auto sameBinding = [](const auto& a, const auto& b) {
                return a.mBase == b.mBase && a.mIdle == b.mIdle
                    && a.mActorModel == b.mActorModel && a.mModel == b.mModel;
            };
            for (const auto* slot : {&update.mPlayback.mRequests.mPrimary, &update.mPlayback.mRequests.mSecondary,
                     &update.mPlayback.mRequests.mRetired[0], &update.mPlayback.mRequests.mRetired[1]})
                if (*slot)
                    for (const auto* previousSlot : {&old.mRequests.mPrimary, &old.mRequests.mSecondary,
                             &old.mRequests.mRetired[0], &old.mRequests.mRetired[1]})
                    {
                        if (!*previousSlot || (*previousSlot)->mIdentity != (*slot)->mIdentity) continue;
                        const auto id = (*slot)->mIdentity;
                        if ((*previousSlot)->mStatus == 0)
                        {
                            const auto& pending = old.mPendingRequests.at(id);
                            if ((*slot)->mStatus == 0)
                            {
                                const auto& next = update.mPlayback.mPendingRequests.at(id);
                                if (!sameBinding(pending, next) || (!pending.mLoadPending && next.mLoadPending))
                                    throw std::invalid_argument("GetUp playback retargeted or restarted a pending request");
                            }
                            else if (!pending.mLoadPending || !sameBinding(pending, update.mPlayback.requestSelection(id)))
                                throw std::invalid_argument("GetUp delivery has no pending load or changed its selected source");
                        }
                        else if ((*previousSlot)->mResource != (*slot)->mResource
                            || old.requestSelection(id) != update.mPlayback.requestSelection(id))
                            throw std::invalid_argument("GetUp playback changed an existing request selection");
                    }
        }
        const auto sameClock = [](auto a, auto b) {
            return a.has_value() == b.has_value() && (!a || std::bit_cast<std::uint32_t>(*a)
                == std::bit_cast<std::uint32_t>(*b));
        };
        if (update.mResetCombat)
        {
            if (melee) throw std::invalid_argument("combat reset cannot also advance a melee owner");
            if (const auto bow = mBowStates.find(actor); bow != mBowStates.end()) data->mExpectedBow = bow->second;
            data->mExpectedActions = mActions;
            data->mNextActions = scriptedActions ? std::move(scriptedActions) : std::optional(mActions);
            data->mExpectedActionOwners = data->mNextActionOwners = mActionOwners;
            for (auto it = data->mNextActionOwners.begin(); it != data->mNextActionOwners.end();)
                if (it->second == actor)
                {
                    data->mNextActions->consume(it->first);
                    it = data->mNextActionOwners.erase(it);
                }
                else ++it;
        }
        else if (melee)
        {
            if (!melee->isValid() || melee->mData->mOwner != this || melee->mData->mActor != actor
                || !sameClock(update.mClock, std::optional(melee->mData->mNextClock)))
                throw std::invalid_argument("GetUp playback requires its matching prepared melee frame");
        }
        else if (data->mExpectedMelee && !sameClock(update.mClock, data->mExpectedClock))
            throw std::invalid_argument("GetUp playback cannot advance another owner's clock alone");
        const auto* nextMelee = update.mResetCombat ? nullptr : melee ? &melee->mData->mNext
            : data->mExpectedMelee ? &*data->mExpectedMelee : nullptr;
        if (nextMelee && ((nextMelee->mReaction && update.mAction != nextMelee->mReaction->processAction())
                || (nextMelee->mStrike && update.mAction != nextMelee->mStrike->processAction())))
            throw std::invalid_argument("GetUp playback conflicts with an owned melee action");
        data->mMelee = std::move(melee);
        data->mUpdate = std::move(update);
        data->mGraph.emplace(actor, std::move(data->mUpdate.mPlayback));
        if (data->mUpdate.mIdle) data->mIdle.emplace(actor, *data->mUpdate.mIdle);
        if (data->mUpdate.mClock) data->mClock.emplace(actor, *data->mUpdate.mClock);
        if (!mPreparedGetUpIdentity.mValue) mPreparedGetUpIdentity.mValue = std::make_shared<const char>();
        data->mIdentity = mPreparedGetUpIdentity.mValue;
        return std::unique_ptr<PreparedGetUpPlayback>(new PreparedGetUpPlayback(std::move(data)));
    }

    bool OblivionCombatService::PreparedGetUpPlayback::commit() noexcept
    {
        using std::swap;
        if (!isValid()) return false;
        auto& data = *mData;
        auto& owner = *data.mOwner;
        const auto publish = [&](auto& target, auto& staged) {
            const auto found = target.find(data.mActor);
            if (staged.empty()) { if (found != target.end()) target.erase(found); }
            else if (found == target.end()) target.insert(staged.extract(staged.begin()));
            else swap(found->second, staged.begin()->second);
        };
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeGetUpPlayback>);
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeGetUpIdle>);
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeMeleeState>);
        if (data.mMelee)
        {
            auto& frame = *data.mMelee->mData;
            std::swap(owner.mMeleeStates.find(data.mActor)->second, frame.mNext);
            frame.mCommitted = true;
        }
        if (data.mUpdate.mResetCombat)
        {
            owner.mMeleeStates.erase(data.mActor);
            owner.mBowStates.erase(data.mActor);
            owner.mSpellCasts.erase(data.mActor);
            swap(owner.mActions, *data.mNextActions);
            owner.mActionOwners.swap(data.mNextActionOwners);
            owner.mPreparedReleaseIdentity.mValue.reset();
        }
        publish(owner.mGetUpPlayback, data.mGraph);
        publish(owner.mGetUpIdles, data.mIdle);
        publish(owner.mAnimationClocks, data.mClock);
        auto& values = owner.mActorValues.find(data.mActor)->second;
        values.mProcessKnockedState = data.mUpdate.mKnockedState;
        values.mProcessAction = data.mUpdate.mAction;
        owner.mCombatRngState = data.mUpdate.mRandom.mNextState;
        data.mCommitted = true;
        owner.mPreparedGetUpIdentity.mValue.reset();
        return true;
    }
}
