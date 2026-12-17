#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/state/saveversion.hpp>
#include <games/oblivion/mechanics/combatprojection.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwphysics/knockbackview.hpp>
#include <games/oblivion/world/oblivionspawn.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadidle.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <algorithm>
#include <list>
#include <stdexcept>

namespace MWMechanics
{
    using namespace CombatDetail;

    std::int32_t OblivionCombatService::getDeadCount(const ESM::FormKey& base) const
    {
        const auto found = mDeathCounts.find(base);
        if (found == mDeathCounts.end())
            return 0;
        const std::int32_t count = found->second;
        return count >= 32768 ? count - 65536 : count;
    }

    std::optional<float> OblivionCombatService::findActorBreath(const ESM::FormKey& actor) const
    {
        const auto found = mActorBreath.find(actor);
        return found == mActorBreath.end() ? std::nullopt : std::optional(found->second);
    }

    std::optional<ESM4::TimedKnockbackState> OblivionCombatService::actorKnockback(const ESM::FormKey& actor) const
    {
        const auto found = mActorKnockback.find(actor);
        return found == mActorKnockback.end() ? std::nullopt : std::optional(found->second);
    }

    bool OblivionCombatService::applyTimedKnockback(
        const ESM::FormKey& actor, const std::array<float, 3>& worldVector, float duration)
    {
        const auto previous = actorKnockback(actor).value_or(ESM4::TimedKnockbackState{});
        const auto next = ESM4::replaceNativeKnockback(previous, worldVector, duration);
        if (next == previous)
            return false;
        mActorKnockback.insert_or_assign(actor, next);
        return true;
    }

    bool OblivionCombatService::syncActorKnockback(const ESM::FormKey& actor,
        const ESM4::TimedKnockbackState& expected, const ESM4::TimedKnockbackState& updated)
    {
        return MWPhysics::KnockbackView::commit(mActorKnockback, actor, expected, updated);
    }

    std::optional<ESM4::RuntimeActorRagdoll> OblivionCombatService::actorRagdoll(const ESM::FormKey& actor) const
    {
        const auto found = mActorRagdolls.find(actor);
        return found == mActorRagdolls.end() ? std::nullopt : std::optional(found->second);
    }

    namespace
    {
        void validatePhysicalPoseUpdate(const std::optional<ESM4::RuntimeActorRagdoll>& expected,
            const std::optional<ESM4::RuntimeActorRagdoll>& updated,
            const ESM4::RuntimeActorValues* values, const ESM4::RuntimeActorLife* life)
        {
            updated->validate();
            if (!values || !life
                || values->mBase != updated->mBase || life->mBase != updated->mBase)
                throw std::invalid_argument("native physical pose requires a matching actor/base/lifecycle owner");
            if (expected)
            {
                if (expected->mBase != updated->mBase || expected->mModel != updated->mModel
                    || expected->mAssetHash != updated->mAssetHash || expected->mBodies.size() != updated->mBodies.size())
                    throw std::invalid_argument("native physical pose cannot replace a bound asset");
                for (std::size_t i = 0; i < expected->mBodies.size(); ++i)
                    if (expected->mBodies[i].mRecord != updated->mBodies[i].mRecord
                        || expected->mBodies[i].mNodeRecord != updated->mBodies[i].mNodeRecord)
                        throw std::invalid_argument("native physical pose cannot replace a bound body identity");
            }
        }
    }

    struct OblivionCombatService::PreparedActorRagdollUpdate::Impl
    {
        OblivionCombatService* mOwner;
        std::weak_ptr<const char> mIdentity;
        ESM::FormKey mActor;
        std::optional<ESM4::RuntimeActorRagdoll> mExpected;
        std::optional<ESM4::RuntimeActorValues> mValues;
        std::optional<ESM4::RuntimeActorLife> mLife;
        std::map<ESM::FormKey, ESM4::RuntimeActorRagdoll> mNext;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedActorRagdollUpdate::PreparedActorRagdollUpdate(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedActorRagdollUpdate::~PreparedActorRagdollUpdate() = default;

    bool OblivionCombatService::PreparedActorRagdollUpdate::isValid() const noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->validateActorRagdollUpdate(*this);
    }

    bool OblivionCombatService::PreparedActorRagdollUpdate::commit() noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->commitActorRagdollUpdate(*this);
    }

    std::unique_ptr<OblivionCombatService::PreparedActorRagdollUpdate>
    OblivionCombatService::prepareActorRagdollUpdate(const ESM::FormKey& actor,
        const std::optional<ESM4::RuntimeActorRagdoll>& expected,
        const std::optional<ESM4::RuntimeActorRagdoll>& updated)
    {
        const auto found = mActorRagdolls.find(actor);
        if (expected ? found == mActorRagdolls.end() || found->second != *expected
                     : found != mActorRagdolls.end())
            return {};
        auto data = std::make_unique<PreparedActorRagdollUpdate::Impl>();
        data->mOwner = this;
        data->mActor = actor;
        data->mExpected = expected;
        if (updated)
        {
            const auto* values = findActorValues(actor);
            const auto* life = findActorLife(actor);
            validatePhysicalPoseUpdate(expected, updated, values, life);
            data->mValues = *values;
            data->mLife = *life;
            data->mNext.emplace(actor, *updated);
        }
        if (!mPreparedRagdollIdentity.mValue)
            mPreparedRagdollIdentity.mValue = std::make_shared<const char>();
        data->mIdentity = mPreparedRagdollIdentity.mValue;
        return std::unique_ptr<PreparedActorRagdollUpdate>(new PreparedActorRagdollUpdate(std::move(data)));
    }

    bool OblivionCombatService::validateActorRagdollUpdate(const PreparedActorRagdollUpdate& update) const noexcept
    {
        const auto* data = update.mImpl.get();
        if (!data || data->mOwner != this || data->mCommitted || data->mIdentity.expired()
            || data->mIdentity.lock() != mPreparedRagdollIdentity.mValue)
            return false;
        const auto found = mActorRagdolls.find(data->mActor);
        if (data->mExpected ? found == mActorRagdolls.end() || found->second != *data->mExpected
                            : found != mActorRagdolls.end())
            return false;
        if (!data->mNext.empty())
        {
            const auto* values = findActorValues(data->mActor);
            const auto* life = findActorLife(data->mActor);
            if (!values || !life || *values != *data->mValues || *life != *data->mLife) return false;
        }
        return true;
    }

    bool OblivionCombatService::commitActorRagdollUpdate(PreparedActorRagdollUpdate& update) noexcept
    {
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorRagdoll>);
        if (!validateActorRagdollUpdate(update)) return false;
        auto& data = *update.mImpl;
        const auto found = mActorRagdolls.find(data.mActor);
        if (data.mNext.empty())
        {
            if (found != mActorRagdolls.end()) mActorRagdolls.erase(found);
        }
        else if (found == mActorRagdolls.end())
            mActorRagdolls.insert(data.mNext.extract(data.mNext.begin()));
        else
            std::swap(found->second, data.mNext.begin()->second);
        data.mCommitted = true;
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    bool OblivionCombatService::syncActorRagdoll(const ESM::FormKey& actor,
        const std::optional<ESM4::RuntimeActorRagdoll>& expected,
        const std::optional<ESM4::RuntimeActorRagdoll>& updated)
    {
        const auto found = mActorRagdolls.find(actor);
        if (expected ? found == mActorRagdolls.end() || found->second != *expected
                     : found != mActorRagdolls.end())
            return false;
        if (!updated)
        {
            if (found != mActorRagdolls.end())
                mActorRagdolls.erase(found);
            mPreparedRagdollIdentity.mValue.reset();
            return true;
        }
        validatePhysicalPoseUpdate(expected, updated, findActorValues(actor), findActorLife(actor));
        auto candidate = *updated;
        if (found == mActorRagdolls.end())
            mActorRagdolls.emplace(actor, std::move(candidate));
        else
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorRagdoll>);
            std::swap(found->second, candidate);
        }
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    bool OblivionCombatService::syncActorRagdolls(const PhysicalPoseUpdates& updates)
    {
        // Check the entire compare-and-swap input before validating updates or
        // allocating a candidate. No stale later owner can publish an earlier one.
        for (const auto& [actor, update] : updates)
        {
            const auto found = mActorRagdolls.find(actor);
            if (update.first ? found == mActorRagdolls.end() || found->second != *update.first
                             : found != mActorRagdolls.end())
                return false;
        }
        for (const auto& [actor, update] : updates)
            if (update.second)
                validatePhysicalPoseUpdate(
                    update.first, update.second, findActorValues(actor), findActorLife(actor));
        if (updates.empty())
            return true;
        auto candidate = mActorRagdolls;
        for (const auto& [actor, update] : updates)
        {
            if (update.second)
                candidate.insert_or_assign(actor, *update.second);
            else
                candidate.erase(actor);
        }
        // All validation and allocations have finished. Unmentioned owners,
        // actor values/life, action IDs, and events retain their live authority.
        static_assert(noexcept(mActorRagdolls.swap(candidate)));
        mActorRagdolls.swap(candidate);
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    void OblivionCombatService::capture(ESM4::RuntimeState& state) const
    {
        const bool reputation = std::any_of(mActorValues.begin(), mActorValues.end(),
            [](const auto& entry) { return entry.second.mReputation.has_value(); });
        if (reputation && (state.mVersion < ESM4::SaveVersion::Reputation || state.mPlayer.mActorValues.contains("infamy")))
            throw std::invalid_argument("owned Player reputation requires v46 without legacy Infamy authority");
        if (state.mVersion < ESM4::SaveVersion::CrimeContracts && mCrimeContracts != ESM4::CrimeStateContracts{})
            throw std::invalid_argument("native crime contracts require an Oblivion v42+ save");
        if (state.mVersion == ESM4::SaveVersion::CrimeContracts)
            for (const auto& incident : mCrimeContracts.mIncidents)
            {
                const double delta = incident.mOutcome.mBountyDelta;
                if (std::trunc(delta) != delta || (delta == 0 && std::signbit(delta))
                    || delta < std::numeric_limits<std::int32_t>::min()
                    || delta > std::numeric_limits<std::int32_t>::max())
                    throw std::invalid_argument("fractional crime bounty delta requires an Oblivion v43+ save");
            }
        if (state.mVersion < ESM4::SaveVersion::Bounty && std::any_of(mActorValues.begin(), mActorValues.end(),
                [](const auto& entry) { return entry.second.mBounty.has_value(); }))
            throw std::invalid_argument("owned crime gold requires an Oblivion v44+ save");
        auto crime = mCrimeContracts;
        if (state.mProfile != ESM::GameProfile::Oblivion || state.mVersion < ESM4::SaveVersion::PhysicalActions
            || state.mVersion > ESM4::CurrentRuntimeStateVersion)
            throw std::invalid_argument("native physical actions require an Oblivion v8+ save");
        if (state.mVersion < ESM4::SaveVersion::MeleeIntent && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mAiIntent.has_value(); }))
            throw std::invalid_argument("native melee AI intent requires an Oblivion v28+ save");
        if (state.mVersion < ESM4::SaveVersion::CombatRandomState && mCombatRngState != 1)
            throw std::invalid_argument("native combat random state requires an Oblivion v27+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorKnockback && !mActorKnockback.empty())
            throw std::invalid_argument("native actor knockback requires an Oblivion v30+ save");
        if (state.mVersion < ESM4::SaveVersion::GetUpPlayback && !mGetUpPlayback.empty())
            throw std::invalid_argument("GetUp playback ownership requires schema72");
        if (state.mVersion < ESM4::SaveVersion::GetUpSelections && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return !entry.second.mRequestSelections.empty(); }))
            throw std::invalid_argument("GetUp request selections require schema73");
        if (state.mVersion < ESM4::SaveVersion::PendingGetUpRequests && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return !entry.second.mPendingRequests.empty(); }))
            throw std::invalid_argument("Pending GetUp requests require schema74");
        if (state.mVersion < ESM4::SaveVersion::PhysicalHit && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return entry.second.mPhysicalHit.has_value(); }))
            throw std::invalid_argument("Owned physical hit requires schema75");
        if (state.mVersion < ESM4::SaveVersion::GetUpIdles && !mGetUpIdles.empty())
            throw std::invalid_argument("selected GetUp IDLE ownership requires schema71");
        if (state.mVersion < ESM4::SaveVersion::ActorRagdolls && !mActorRagdolls.empty())
            throw std::invalid_argument("native physical poses require an Oblivion v31+ save");
        if (state.mVersion < ESM4::SaveVersion::BowHoldLatch && std::any_of(mBowStates.begin(), mBowStates.end(),
                [](const auto& entry) { return entry.second.mPlayerHoldLatched; }))
            throw std::invalid_argument("native Player bow hold latch requires an Oblivion v39+ save");
        if (state.mVersion < ESM4::SaveVersion::BowPlayback && !mBowStates.empty())
            throw std::invalid_argument("native owned bow playback requires an Oblivion v38+ save");
        if (state.mVersion < ESM4::SaveVersion::MeleeReactions && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mReaction.has_value(); }))
            throw std::invalid_argument("native owned melee reactions require an Oblivion v54+ save");
        if (state.mVersion < ESM4::SaveVersion::FirstPersonMelee && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mFirstPerson.has_value(); }))
            throw std::invalid_argument("native first-person melee ownership requires an Oblivion v57+ save");
        if (state.mVersion < ESM4::SaveVersion::HeldBlocks && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return !entry.second.mHeldBlocks.empty()
                    || (entry.second.mFirstPerson && !entry.second.mFirstPerson->mHeldBlocks.empty());
            }))
            throw std::invalid_argument("native held-block cache history requires an Oblivion v61+ save");
        if (state.mVersion < ESM4::SaveVersion::PassiveSequences && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return entry.second.mPassiveSequence
                    || (entry.second.mFirstPerson && entry.second.mFirstPerson->mPassiveSequence);
            }))
            throw std::invalid_argument("native passive slot3 ownership requires an Oblivion v59+ save");
        if (state.mVersion < ESM4::SaveVersion::SequenceRetirement && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return !entry.second.mRetiringSequences.empty()
                    || (entry.second.mReaction && entry.second.mReaction->mInactive);
            }))
            throw std::invalid_argument("native melee retirement ownership requires an Oblivion v55+ save");
        if (state.mVersion < ESM4::SaveVersion::PlayerBowTimer && mPlayerBowTimer)
            throw std::invalid_argument("native Player bow timer requires an Oblivion v37+ save");
        if (state.mVersion < ESM4::SaveVersion::AnimationClocks && (!mAnimationClocks.empty()
                || std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                    return entry.second.mStrike && entry.second.mStrike->mSequenceTiming.has_value();
                })))
            throw std::invalid_argument("native animation timing requires an Oblivion v23+ save");
        if (state.mVersion < ESM4::SaveVersion::MeleeStates && !mMeleeStates.empty())
            throw std::invalid_argument("native melee state requires an Oblivion v21+ save");
        if (state.mVersion < ESM4::SaveVersion::OrdinaryMeleePhase)
            for (const auto& [actor, melee] : mMeleeStates)
                if (melee.mStrike && melee.mStrike->mOrdinaryPhase != ESM4::OrdinaryMeleePhase::Start)
                    throw std::invalid_argument("native ordinary melee phase requires an Oblivion v22+ save");
        if (state.mVersion < ESM4::SaveVersion::PhysicalActionOwners && !mActionOwners.empty())
            throw std::invalid_argument("native physical action owners require an Oblivion v20+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorValues && !mActorValues.empty())
            throw std::invalid_argument("native actor values require an Oblivion v9+ save");
        if (state.mVersion < ESM4::SaveVersion::EssentialOverrides && std::ranges::any_of(mActorBases,
                [](const auto& entry) { return entry.second.mEssential.has_value(); }))
            throw std::invalid_argument("native essential base overrides require an Oblivion v84+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorBases && !mActorBases.empty())
            throw std::invalid_argument("native actor base overrides require an Oblivion v11+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorLife && (!mActorLife.empty() || !mPendingDeathEvents.empty() || mNextDeathEvent != 1))
            throw std::invalid_argument("native actor lifecycle requires an Oblivion v12+ save");
        if (state.mVersion < ESM4::SaveVersion::DeathCounts && !mDeathCounts.empty())
            throw std::invalid_argument("native death counts require an Oblivion v13+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorBreath && !mActorBreath.empty())
            throw std::invalid_argument("native actor breath requires an Oblivion v14+ save");
        if (state.mVersion < ESM4::SaveVersion::CombatEngagements && !mCombatOpponents.empty())
            throw std::invalid_argument("native combat engagements require an Oblivion v15+ save");
        if (state.mVersion < ESM4::SaveVersion::ActorClocks && (mActorManagerTime != 0.f || !mActorUpdateTimes.empty()))
            throw std::invalid_argument("native actor clocks require an Oblivion v16+ save");
        decltype(state.mNativeCombatEngagements) engagements;
        for (const auto& [actor, opponents] : mCombatOpponents)
            for (const auto& opponent : opponents)
                if (actor < opponent)
                    engagements.emplace(actor, opponent);
        auto breath = mActorBreath;
        auto updateTimes = mActorUpdateTimes;
        auto deathCounts = mDeathCounts;
        std::vector<ESM4::RuntimeActorLife> lives;
        lives.reserve(mActorLife.size());
        for (const auto& [key, life] : mActorLife)
            lives.push_back(life);
        std::vector<ESM4::RuntimeActorDeathEvent> events(mPendingDeathEvents.begin(), mPendingDeathEvents.end());
        std::vector<ESM4::RuntimeActorBaseOverride> bases;
        bases.reserve(mActorBases.size());
        for (const auto& [key, base] : mActorBases)
            bases.push_back(base);
        std::vector<ESM4::RuntimeActorValues> actors;
        actors.reserve(mActorValues.size());
        for (const auto& [key, actor] : mActorValues)
        {
            if (state.mVersion < ESM4::SaveVersion::MeleeEnchantments && !actor.mMeleeEnchantmentModifiers.empty())
                throw std::invalid_argument("native timed melee enchantments require an Oblivion v117+ save");
            if (state.mVersion < ESM4::SaveVersion::FireWeakness && !actor.mFireWeakness.empty())
                throw std::invalid_argument("native fire weakness requires an Oblivion v113+ save");
            if (state.mVersion < ESM4::SaveVersion::TimedWeaponPoison && !actor.mWeaponPoisonEffects.empty())
                throw std::invalid_argument("native timed poison requires an Oblivion v105+ save");
            if (state.mVersion < ESM4::SaveVersion::PotionAttributes && !actor.mPotionAttributeEffects.empty())
                throw std::invalid_argument("native potion attributes require an Oblivion v94+ save");
            if (state.mVersion < ESM4::SaveVersion::ScrollChameleon && !actor.mScrollChameleon.empty())
                throw std::invalid_argument("native scroll Chameleon requires an Oblivion v93+ save");
            if (state.mVersion < ESM4::SaveVersion::IngredientEndurance)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue == ESM4::AV::Endurance)
                        throw std::invalid_argument("ingredient Endurance restoration requires an Oblivion v102+ save");
            if (state.mVersion < ESM4::SaveVersion::IngredientTarget)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue != ESM4::AV::Fatigue)
                        throw std::invalid_argument("ingredient Health drain requires an Oblivion v100+ save");
            if (state.mVersion < ESM4::SaveVersion::IngredientPotency)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mMagnitude != 5.f || effect.mDuration != 1.f)
                        throw std::invalid_argument("resolved ingredient potency requires an Oblivion v98+ save");
            if (state.mVersion < ESM4::SaveVersion::IngredientRestoration && !actor.mIngredientRestoration.empty())
                throw std::invalid_argument("native ingredient restoration requires an Oblivion v92+ save");
            if (state.mVersion < ESM4::SaveVersion::MeleeParalysis && !actor.mMeleeParalysis.empty())
                throw std::invalid_argument("native melee paralysis requires an Oblivion v70+ save");
            if (state.mVersion < ESM4::SaveVersion::ProcessAction && actor.mProcessAction)
                throw std::invalid_argument("native process action requires an Oblivion v26+ save");
            if (state.mVersion < ESM4::SaveVersion::KnockedState && actor.mProcessKnockedState)
                throw std::invalid_argument("native process knocked state requires an Oblivion v25+ save");
            if (state.mVersion < ESM4::SaveVersion::PlayerFormValues && actor.mPlayerFormValues)
                throw std::invalid_argument("native player form values require an Oblivion v10+ save");
            if (state.mVersion < ESM4::SaveVersion::NonPlayerHealth && actor.mNonPlayerFormHealth)
                throw std::invalid_argument("native nonplayer form Health requires an Oblivion v17+ save");
            if (state.mVersion < ESM4::SaveVersion::PassiveAbilities && actor.mPassiveAbilities)
                throw std::invalid_argument("native passive ownership requires an Oblivion v18+ save");
            if (state.mVersion < ESM4::SaveVersion::LeveledContactSpells && actor.mLeveledContactSpells)
                throw std::invalid_argument("native leveled contact spells require an Oblivion v79+ save");
            if (state.mVersion < ESM4::SaveVersion::PassiveSpellType && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    if (ability.mSpellType != ESM4::SpellData::Ability)
                        throw std::invalid_argument("native disease ownership requires an Oblivion v78+ save");
            if (state.mVersion < ESM4::SaveVersion::InitialAbilityMagnitude && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    for (const auto& effect : ability.mEffects)
                        if (effect.mInitialMagnitude)
                            throw std::invalid_argument("native passive initial magnitude requires an Oblivion v19+ save");
            actors.push_back(actor);
        }
        auto actions = mActions.capture();
        auto actionOwners = mActionOwners;
        if (state.mVersion < ESM4::SaveVersion::Dodge && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mDodge.has_value(); }))
            throw std::invalid_argument("blocking dodge requires an Oblivion v77+ save");
        auto meleeStates = mMeleeStates;
        if (state.mVersion < ESM4::SaveVersion::SpellCasts && !mSpellCasts.empty())
            throw std::invalid_argument("Pending native casts require schema87");
        auto spellCasts = mSpellCasts;
        auto bowStates = mBowStates;
        auto animationClocks = mAnimationClocks;
        auto knockback = mActorKnockback;
        auto ragdolls = mActorRagdolls;
        auto getupIdles = mGetUpIdles;
        auto getupPlayback = mGetUpPlayback;
        state.mCombatRngState = mCombatRngState;
        state.mNativeActorBases.swap(bases);
        state.mNativeActorValues.swap(actors);
        state.mPhysicalActions = std::move(actions);
        state.mNativeCrime = std::move(crime);
        state.mPhysicalActionOwners.swap(actionOwners);
        state.mNativeMeleeStates.swap(meleeStates);
        state.mNativeBowStates.swap(bowStates);
        state.mNativeSpellCasts.swap(spellCasts);
        state.mNativeAnimationClocks.swap(animationClocks);
        state.mNativePlayerBowTimer = mPlayerBowTimer;
        state.mNativeActorKnockback.swap(knockback);
        state.mNativeActorRagdolls.swap(ragdolls);
        state.mNativeGetUpIdles.swap(getupIdles);
        state.mNativeGetUpPlayback.swap(getupPlayback);
        state.mNativeActorLife.swap(lives);
        state.mNativeDeathCounts.swap(deathCounts);
        state.mNativeActorBreath.swap(breath);
        state.mNativeActorManagerTime = mActorManagerTime;
        state.mNativeActorUpdateTimes.swap(updateTimes);
        state.mNativeCombatEngagements.swap(engagements);
        state.mPendingDeathEvents.swap(events);
        state.mNextDeathEvent = mNextDeathEvent;
    }

    void OblivionCombatService::validateRestoredPlayerBinding() const
    {
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        for (const auto& [key, values] : mActorValues)
            if (values.mOwner == ESM4::ActorValueOwner::Player || key == playerKey)
                validatePlayerIdentity(values);
    }

    struct OblivionCombatService::PreparedRestoredActorState::Impl
    {
        OblivionCombatService* mTarget;
        OblivionCombatService mReplacement;
        std::optional<OblivionActorProjection> mPlayer;
        std::list<PreparedNonPlayerView> mResidents;

        explicit Impl(OblivionCombatService& target)
            : mTarget(&target) {}
    };

    OblivionCombatService::PreparedRestoredActorState::PreparedRestoredActorState(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedRestoredActorState::~PreparedRestoredActorState() = default;
    OblivionCombatService::PreparedRestoredActorState::PreparedRestoredActorState(
        PreparedRestoredActorState&&) noexcept = default;
    OblivionCombatService::PreparedRestoredActorState&
    OblivionCombatService::PreparedRestoredActorState::operator=(PreparedRestoredActorState&&) noexcept = default;

    bool OblivionCombatService::PreparedRestoredActorState::commit() noexcept
    {
        if (!mImpl || !mImpl->mTarget)
            return false;
        static_assert(std::is_nothrow_move_assignable_v<OblivionCombatService>);
        *mImpl->mTarget = std::move(mImpl->mReplacement);
        if (mImpl->mPlayer)
            mImpl->mPlayer->commit();
        for (auto& view : mImpl->mResidents)
            view.commit();
        mImpl->mTarget = nullptr;
        return true;
    }

    OblivionCombatService::PreparedRestoredActorState OblivionCombatService::prepareRestoredActorState(
        OblivionCombatService&& replacement, std::span<const MWWorld::Ptr> residents, MWWorld::Player* player)
    {
        if (this == &replacement)
            throw std::invalid_argument("native restore replacement aliases live authority");
        replacement.validateRestoredPlayerBinding();
        auto plan = std::make_unique<PreparedRestoredActorState::Impl>(*this);
        auto& authority = replacement;
        if (const auto* values = authority.findActorValues(ESM::FormKey::dynamic("player", 1)))
        {
            if (!player || player->getPlayer().isEmpty())
                throw std::invalid_argument("native restore requires a ready Player view");
            const auto ptr = player->getPlayer();
            plan->mPlayer.emplace(ptr.getClass().getNpcStats(ptr),
                actorProjection(*values, authority.findActorBase(values->mBase),
                    authority.findActorLife(values->mActor), authority.mPlayerApparelModifiers));
        }
        std::map<ESM::FormKey, MWWorld::Ptr> seen;
        for (const auto& actor : residents)
        {
            if (actor.isEmpty())
                continue;
            const auto* values = authority.findActorValues(actor.getCellRef().getFormKey());
            if (!values || values->mOwner != ESM4::ActorValueOwner::NonPlayer)
                continue;
            // Validate even duplicate keys so a second conflicting live owner
            // cannot hide behind the first resident's identity.
            validateNonPlayerIdentity(actor, *values);
            const auto [owner, inserted] = seen.emplace(values->mActor, actor);
            if (!inserted)
            {
                if (owner->second != actor)
                    throw std::invalid_argument("native restore has multiple live owners for one actor key");
                continue;
            }
            plan->mResidents.emplace_back(actor, *values, authority.findActorBase(values->mBase),
                authority.findActorLife(values->mActor));
        }
        // Rejection must leave the caller's replacement intact for retry.
        plan->mReplacement = std::move(replacement);
        return PreparedRestoredActorState(std::move(plan));
    }

    void OblivionCombatService::installRestoredActorState(OblivionCombatService&& replacement,
        std::span<const MWWorld::Ptr> residents, MWWorld::Player* player)
    {
        auto plan = prepareRestoredActorState(std::move(replacement), residents, player);
        plan.commit();
    }

    void OblivionCombatService::restore(const ESM4::RuntimeState& state, const MWWorld::ESMStore& store)
    {
        state.validate();
        for (const auto& reference : state.mReferences)
            MWWorld::validateOblivionLevelledActor(store, reference);
        for (const auto& [actor, idle] : state.mNativeGetUpIdles)
        {
            const auto* record = store.search<ESM4::IdleAnimation>(idle.mIdle);
            if (!record || std::string_view(record->mModel.getOriginal()).substr(
                    0, record->mModel.getOriginal().find('\0')) != idle.mModel)
                throw std::invalid_argument("Saved GetUp IDLE differs from winning content");
        }
        for (const auto& [actor, graph] : state.mNativeGetUpPlayback)
        {
            for (const auto& [id, resource] : graph.mResources)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(resource.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != resource.mModel)
                    throw std::invalid_argument("Saved GetUp graph IDLE differs from winning content");
            }
            for (const auto& [request, selection] : graph.mRequestSelections)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(selection.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != selection.mModel)
                    throw std::invalid_argument("Saved GetUp request IDLE differs from winning content");
            }
            for (const auto& [request, pending] : graph.mPendingRequests)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(pending.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != pending.mModel)
                    throw std::invalid_argument("Saved pending GetUp IDLE differs from winning content");
            }
        }
        for (const auto& actor : state.mNativeActorValues)
            if (actor.mOwner == ESM4::ActorValueOwner::Player && actor.mBuoyancy)
            {
                const auto& effect = *actor.mBuoyancy;
                const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                const auto profile = spell ? MWWorld::resolveOblivionBuoyancy(store, *spell) : std::nullopt;
                if (!profile || effect.mRemaining > profile->mDuration)
                    throw std::invalid_argument("Saved Buoyancy differs from its winning spell");
            }
            else if (actor.mOwner == ESM4::ActorValueOwner::NonPlayer)
            {
                nonPlayerContentIsCreature(actor, store);
                for (const auto& effect : actor.mFireWeakness)
                {
                    const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                    if (!spell || !MWWorld::resolveOblivionSelfFireWeakness(store, *spell)
                        || effect.mRemaining > spell->mEffects.front().mDuration)
                        throw std::invalid_argument("Saved fire weakness differs from its winning spell");
                }
                for (const auto& effect : actor.mSpellChameleon)
                {
                    const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                    const auto resolved = spell ? MWWorld::resolveOblivionScriptedUtilitySpell(store, *spell)
                                                : std::nullopt;
                    if (!resolved || resolved->mEffectCode != ESM::fourCC("CHML")
                        || effect.mMagnitude != resolved->mMagnitude || effect.mRemaining > spell->mEffects.front().mDuration)
                        throw std::invalid_argument("Saved spell Chameleon differs from its winning spell");
                }
            }
        std::map<ESM::FormKey, ESM::FormKey> combatStyleOverrides;
        for (const auto& base : state.mNativeActorBases)
        {
            const bool creature = base.mBase == ESM::FormKey::dynamic("player-base", 1)
                ? false : nativeBaseIsCreature(base.mBase, store);
            if (creature != (base.mKind == ESM4::ActorBaseKind::Creature))
                throw std::invalid_argument("native actor base override kind mismatch: " + base.mBase.serialize());
            if (base.mCombatStyle)
            {
                MWWorld::resolveOblivionCombatPolicy(
                    store, base.mBase, MWWorld::buildOblivionCombatDefaults(store), base.mCombatStyle);
                combatStyleOverrides.emplace(base.mBase, *base.mCombatStyle);
            }
            if (base.mClass)
            {
                const auto* cls = store.search<ESM4::Class>(*base.mClass);
                if (!cls || (cls->mFlags & ESM4::Rec_Deleted))
                    throw std::invalid_argument("saved actor class is unresolved");
            }
            if (base.mFactions)
                for (const auto& membership : *base.mFactions)
                {
                    const auto* faction = store.search<ESM4::Faction>(membership.mFaction);
                    if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                        throw std::invalid_argument("saved actor base faction is unresolved");
                }
        }
        for (const auto& [base, count] : state.mNativeDeathCounts)
            if (base != ESM::FormKey::dynamic("player-base", 1))
                nativeBaseIsCreature(base, store); // Requires an actual winning NPC/creature base.
        const auto validateLifeIdentity = [&](const ESM::FormKey& actor, const ESM::FormKey& base) {
            if (actor == state.mPlayer.mReference)
            {
                if (base != ESM::FormKey::dynamic("player-base", 1) && nativeBaseIsCreature(base, store))
                    throw std::invalid_argument("native player life requires an NPC base");
                return;
            }
            ESM4::RuntimeActorValues identity;
            identity.mActor = actor;
            identity.mBase = base;
            nonPlayerContentIsCreature(identity, store);
        };
        std::map<ESM::FormKey, ESM::FormKey> references;
        std::map<ESM::FormKey, ESM::FormKey> copiedCombatStyles;
        for (const auto& reference : state.mReferences)
        {
            references.emplace(reference.mKey, reference.mBase);
            if (const auto style = MWWorld::oblivionCopiedActorCombatStyle(reference))
            {
                MWWorld::resolveOblivionCombatPolicy(
                    store, reference.mBase, MWWorld::buildOblivionCombatDefaults(store), style);
                copiedCombatStyles.emplace(reference.mKey, *style);
            }
        }
        const auto validateSource = [&](const ESM::FormKey& source) {
            if (source.isNull() || source == state.mPlayer.mReference)
                return;
            const auto& base = references.at(source);
            // Authored traps and spell markers can kill an actor without
            // having actor values of their own. Validate the placed source
            // against winning content and keep it as the recorded killer.
            if (const auto* placed = store.search<ESM4::Reference>(source);
                placed && !(placed->mFlags & ESM4::Rec_Deleted) && placed->mBaseKey == base)
                return;
            validateLifeIdentity(source, base);
        };
        for (const auto& life : state.mNativeActorLife)
        {
            validateLifeIdentity(life.mActor, life.mBase);
            validateSource(life.mKiller);
        }
        for (const auto& event : state.mPendingDeathEvents)
            validateSource(event.mKiller);
        for (const auto& [owner, melee] : state.mNativeMeleeStates)
            if (melee.mAiIntent)
            {
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == owner; });
                if (values == state.mNativeActorValues.end())
                    throw std::invalid_argument("restored native melee AI lacks actor authority");
                nonPlayerContentIsCreature(*values, store);
                std::optional<ESM::FormKey> styleOverride;
                if (const auto style = combatStyleOverrides.find(values->mBase); style != combatStyleOverrides.end())
                    styleOverride = style->second;
                if (const auto style = copiedCombatStyles.find(owner); style != copiedCombatStyles.end())
                    styleOverride = style->second;
                if (MWWorld::resolveOblivionCombatPolicy(store, values->mBase,
                        MWWorld::buildOblivionCombatDefaults(store), styleOverride).mStyle != melee.mAiIntent->mStyle)
                    throw std::invalid_argument("restored native melee AI style does not match the actor's combat policy");
            }
        restore(state);
    }

    void OblivionCombatService::restore(const ESM4::RuntimeState& state)
    {
        state.validate();
        auto crime = state.mNativeCrime;
        ESM4::ActionLedger actions;
        actions.restore(state.mPhysicalActions);
        auto actionOwners = state.mPhysicalActionOwners;
        auto meleeStates = state.mNativeMeleeStates;
        auto bowStates = state.mNativeBowStates;
        auto spellCasts = state.mNativeSpellCasts;
        auto animationClocks = state.mNativeAnimationClocks;
        auto knockback = state.mNativeActorKnockback;
        auto ragdolls = state.mNativeActorRagdolls;
        auto getupIdles = state.mNativeGetUpIdles;
        auto getupPlayback = state.mNativeGetUpPlayback;
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> actors;
        for (const auto& actor : state.mNativeActorValues)
            actors.emplace(actor.mActor, actor);
        std::map<ESM::FormKey, ESM4::RuntimeActorBaseOverride> bases;
        for (const auto& base : state.mNativeActorBases)
            bases.emplace(base.mBase, base);
        for (const auto& [key, actor] : actors)
        {
            const auto base = bases.find(actor.mBase);
            if (base != bases.end())
            {
                auto resolved = actor;
                applyActorBase(resolved, &base->second);
                if (resolved != actor)
                    throw std::invalid_argument("native actor snapshot disagrees with shared base override: " + key.serialize());
            }
            // Scalar validation alone does not include integer AI views,
            // dynamic maxima or the NPC outer Magicka scale. Prepare these
            // for both Player and nonplayer snapshots before map replacement
            // or World mutations, including for unloaded actors.
            actorProjection(actor, base == bases.end() ? nullptr : &base->second);
        }
        decltype(mCombatOpponents) opponents;
        for (const auto& [first, second] : state.mNativeCombatEngagements)
        {
            opponents[first].insert(second);
            opponents[second].insert(first);
        }
        auto deathCounts = state.mNativeDeathCounts;
        auto breath = state.mNativeActorBreath;
        auto updateTimes = state.mNativeActorUpdateTimes;
        std::map<ESM::FormKey, ESM4::RuntimeActorLife> lives;
        for (const auto& life : state.mNativeActorLife)
            lives.emplace(life.mActor, life);
        std::deque<ESM4::RuntimeActorDeathEvent> events(state.mPendingDeathEvents.begin(), state.mPendingDeathEvents.end());
        mPreparedReleaseIdentity.mValue.reset();
        mPreparedRagdollIdentity.mValue.reset();
        mPreparedGetUpIdentity.mValue.reset();
        mGetUpLoadIdentity.mValue.reset();
        mActions = std::move(actions);
        mScriptDispositionPair.reset();
        mCombatRngState = state.mCombatRngState;
        std::swap(mCrimeContracts, crime);
        mActionOwners.swap(actionOwners);
        mMeleeStates.swap(meleeStates);
        mBowStates.swap(bowStates);
        mSpellCasts.swap(spellCasts);
        mAnimationClocks.swap(animationClocks);
        mPlayerBowTimer = state.mNativePlayerBowTimer;
        mActorKnockback.swap(knockback);
        mActorRagdolls.swap(ragdolls);
        mGetUpIdles.swap(getupIdles);
        mGetUpPlayback.swap(getupPlayback);
        mActorValues.swap(actors);
        mActorBases.swap(bases);
        mActorLife.swap(lives);
        mDeathCounts.swap(deathCounts);
        mActorBreath.swap(breath);
        mActorManagerTime = state.mNativeActorManagerTime;
        mActorUpdateTimes.swap(updateTimes);
        mCombatOpponents.swap(opponents);
        mPendingDeathEvents.swap(events);
        mNextDeathEvent = state.mNextDeathEvent;
    }
}
