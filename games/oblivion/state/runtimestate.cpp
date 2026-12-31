#include <games/oblivion/rules/magicsource.hpp>
#include <components/esm4/gamehours.hpp>
#include <games/oblivion/rules/ailimits.hpp>
#include <games/oblivion/rules/locomotiongroups.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/furnituremarkers.hpp>
#include <games/oblivion/rules/projectilelimits.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include "getupslots.hpp"
#include <games/oblivion/state/saveversion.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>

#include <components/esm4/ability.hpp>
#include <components/esm4/nativeidle.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include <components/esm4/runtimelimits.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <tuple>

#include <components/esm/defs.hpp>
#include <components/esm4/loadfact.hpp>

namespace ESM4
{
    namespace
    {
        constexpr std::size_t maxPlayerNameBytes = 1024;
        constexpr std::size_t maxInterruptionReasonBytes = 1024;
    }

    namespace
    {
        bool validCalendar(const CalendarInstant& instant)
        {
            return isValidCalendarInstant(instant);
        }

        void validateOwnershipExtras(std::optional<std::int32_t> rank,
            const ESM::FormKey& global, std::uint32_t version)
        {
            if (version < SaveVersion::OwnershipExtras && (rank || !global.isNull()))
                throw std::runtime_error("Native ownership extras require runtime-state version41");
            if ((!global.isNull() && !global.isContent())
                || ESM::FormKey::deserialize(global.serialize()) != global)
                throw std::runtime_error("Native ownership global requires a canonical content FormKey");
        }

        void validatePosition(const ESM::Position& position)
        {
            for (float value : position.pos)
                if (!std::isfinite(value))
                    throw std::runtime_error("TES4 runtime-state position is not finite");
            for (float value : position.rot)
                if (!std::isfinite(value))
                    throw std::runtime_error("TES4 runtime-state rotation is not finite");
        }

        void validateValue(const RuntimeValue& value)
        {
            if (const double* number = std::get_if<double>(&value); number != nullptr && !std::isfinite(*number))
                throw std::runtime_error("TES4 runtime-state value is not finite");
        }

        void validateScriptValue(const RuntimeScriptValue& value)
        {
            if (const double* number = std::get_if<double>(&value); number != nullptr && !std::isfinite(*number))
                throw std::runtime_error("TES4 runtime-state script value is not finite");
            if (const ESM::FormKey* key = std::get_if<ESM::FormKey>(&value); key != nullptr && key->isNull())
                throw std::runtime_error("TES4 runtime-state script reference value is null");
        }
    }

    void RuntimePassiveAbility::validate() const
    {
        if (mSpell.isNull() || mEffects.empty()
            || (mSpellType != ESM4::SpellData::Disease && mSpellType != ESM4::SpellData::Ability))
            throw std::runtime_error("Invalid TES4 passive ability identity or empty effects");
        if (mEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("TES4 passive ability effect list exceeds the size limit");
        std::set<std::uint32_t> indices;
        for (const auto& effect : mEffects)
            if (!indices.insert(effect.mEffectIndex).second
                || !compiledPassiveValueModifierDefinition(effect.mCode)
                || effect.mActorValue >= AV::Count || !std::isfinite(effect.mStoredMagnitude)
                || (effect.mInitialMagnitude && !std::isfinite(*effect.mInitialMagnitude)))
                throw std::runtime_error("Invalid TES4 passive value-modifier ownership");
    }

    void RuntimeMeleeEnchantmentModifier::validate() const
    {
        const auto validDelta = [&] {
            switch (mActorValue)
            {
                case AV::Health:
                case AV::ResistMagic:
                case AV::ResistShock:
                    return mDelta < 0;
                case AV::Acrobatics:
                case AV::Speechcraft:
                    return mDelta != 0;
                case AV::Silence:
                case TurnUndead:
                    return mDelta == 1;
                default:
                    return false;
            }
        };
        if (!mEnchantment.isContent() || mOtherActor.isNull()
            || ESM::FormKey::deserialize(mEnchantment.serialize()) != mEnchantment
            || ESM::FormKey::deserialize(mOtherActor.serialize()) != mOtherActor
            || !std::isfinite(mDelta) || !validDelta()
            || !std::isfinite(mRemaining) || mRemaining <= 0)
            throw std::runtime_error("Invalid TES4 timed melee enchantment modifier");
    }

    void RuntimeActorValues::validate() const
    {
        if (mLeveledContactSpells)
        {
            if (mOwner != ActorValueOwner::NonPlayer || mLeveledContactSpells->size() > sMaximumCollectionSize)
                throw std::runtime_error("Invalid TES4 leveled contact spell ownership");
            std::set<ESM::FormKey> spells;
            for (const auto& spell : *mLeveledContactSpells)
                if (spell.isNull() || !spells.insert(spell).second)
                    throw std::runtime_error("Invalid or duplicate TES4 leveled contact spell");
        }
        if (mReputation && (mOwner != ActorValueOwner::Player
                || mValues[AV::Fame].mBase != 0 || mValues[AV::Infamy].mBase != 0))
            throw std::runtime_error("Player reputation has foreign ownership or duplicate AV38/39 base authority");
        if (mBounty)
        {
            if (!std::isfinite(mBounty->mNormal) || mBounty->mNormal < 0
                || !std::isfinite(mBounty->mShiveringIsles))
                throw std::runtime_error("Invalid TES4 crime gold storage");
            if (mOwner != ActorValueOwner::Player && (mPlayerInShiveringIsles || mBounty->mShiveringIsles != 0))
                throw std::runtime_error("Nonplayer crime gold cannot own alternate Player storage");
            if (mValues[AV::Bounty].mBase != 0)
                throw std::runtime_error("Crime gold has duplicate scalar AV37 base authority");
        }
        else if (mPlayerInShiveringIsles)
            throw std::runtime_error("Player realm flag requires owned crime gold");
        if (mActor.isNull() || mBase.isNull())
            throw std::runtime_error("Invalid TES4 native actor-value identity");
        if (mProcessAction && mProcess != ActorValueProcess::Active)
            throw std::runtime_error("TES4 native action code requires an Active process");
        if (mProcessKnockedState && mProcess != ActorValueProcess::Active)
            throw std::runtime_error("TES4 native knocked byte requires an Active process");
        if (mPlayerFormValues && mOwner != ActorValueOwner::Player)
            throw std::runtime_error("TES4 player form values require player ownership");
        if (mNonPlayerFormHealth && (mOwner != ActorValueOwner::NonPlayer
            || mValues[AV::Health].mBase != static_cast<float>(*mNonPlayerFormHealth)))
            throw std::runtime_error("TES4 nonplayer form Health conflicts with owner or resolved float base");
        if (mPassiveAbilities)
        {
            if (mPassiveAbilities->size() > sMaximumCollectionSize)
                throw std::runtime_error("TES4 passive ability ownership list exceeds the size limit");
            std::set<ESM::FormKey> spells;
            for (const auto& ability : *mPassiveAbilities)
            {
                ability.validate();
                if (!spells.insert(ability.mSpell).second)
                    throw std::runtime_error("Duplicate TES4 passive ability ownership");
            }
        }
        if (mIngredientRestoration.size() > sMaximumCollectionSize
            || (!mIngredientRestoration.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 ingredient restoration ownership");
        for (const auto& effect : mIngredientRestoration)
        {
            if (!effect.mIngredient.isContent()
                || ESM::FormKey::deserialize(effect.mIngredient.serialize()) != effect.mIngredient)
                throw std::runtime_error("Invalid TES4 consumed ingredient identity");
            if (effect.mActorValue == AV::Health)
            {
                if (effect.mMagnitude > 0)
                    advanceIngredientHealthRestoration(effect.mElapsed, 0.f, {effect.mMagnitude, effect.mDuration});
                else if (effect.mMagnitude != -5.f || effect.mDuration != 1.f
                    || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0 || effect.mElapsed >= 1.f)
                    throw std::runtime_error("Invalid TES4 ingredient Health drain");
            }
            else if (effect.mActorValue == AV::Fatigue || (effect.mActorValue == AV::Endurance
                && effect.mMagnitude == 5.f && effect.mDuration == 1.f))
                advanceIngredientFatigue(effect.mElapsed, 0.f, {effect.mMagnitude, effect.mDuration});
            else throw std::runtime_error("Unsupported TES4 ingredient actor value");
        }
        if (mScrollChameleon.size() > sMaximumCollectionSize
            || (!mScrollChameleon.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 scroll Chameleon ownership");
        if (mFireWeakness.size() > sMaximumCollectionSize || (!mFireWeakness.empty() && mOwner != ActorValueOwner::NonPlayer))
            throw std::runtime_error("Invalid TES4 fire weakness ownership");
        std::set<ESM::FormKey> weaknessSources;
        for (const auto& effect : mFireWeakness)
            if (!effect.mSpell.isContent() || !weaknessSources.insert(effect.mSpell).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 fire weakness effect");
        if (mSpellChameleon.size() > sMaximumCollectionSize
            || (!mSpellChameleon.empty() && mOwner != ActorValueOwner::NonPlayer))
            throw std::runtime_error("Invalid TES4 spell Chameleon ownership");
        std::set<ESM::FormKey> spellChameleonSources;
        for (const auto& effect : mSpellChameleon)
            if (!effect.mSpell.isContent() || !spellChameleonSources.insert(effect.mSpell).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 spell Chameleon effect");
        if (mBuoyancy && (mOwner != ActorValueOwner::Player || !mBuoyancy->mSpell.isContent()
                || !std::isfinite(mBuoyancy->mMagnitude) || mBuoyancy->mMagnitude < 0
                || !std::isfinite(mBuoyancy->mRemaining) || mBuoyancy->mRemaining <= 0))
            throw std::runtime_error("Invalid TES4 Buoyancy effect");
        if (mFrostShell && (mOwner != ActorValueOwner::Player
                || !mFrostShell->mSpell.isContent() || !std::isfinite(mFrostShell->mMagnitude)
                || mFrostShell->mMagnitude <= 0 || !std::isfinite(mFrostShell->mRemaining)
                || mFrostShell->mRemaining <= 0))
            throw std::runtime_error("Invalid TES4 Frost Shell effect");
        if (mFortifyEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("Invalid TES4 Fortify effect ownership");
        std::set<std::pair<ESM::FormKey, std::uint8_t>> fortifyEffects;
        for (const auto& effect : mFortifyEffects)
        {
            if (mOwner != ActorValueOwner::Player
                && effect.mActorValue != AV::Health)
                throw std::runtime_error("Invalid TES4 Fortify effect ownership");
            if (!effect.mSpell.isContent() || effect.mActorValue > ESM4::AV::Magicka
                || !fortifyEffects.emplace(effect.mSpell, effect.mActorValue).second
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude == 0
                || (effect.mMagnitude < 0 && effect.mActorValue >= ESM4::AV::Health)
                || !std::isfinite(effect.mRemaining) || effect.mRemaining <= 0)
                throw std::runtime_error("Invalid TES4 Fortify effect");
        }
        std::set<ESM::FormKey> chameleonSources;
        for (const auto& effect : mScrollChameleon)
        {
            effect.validate();
            if (!chameleonSources.insert(effect.mEnchantment).second)
                throw std::runtime_error("Duplicate TES4 Chameleon enchantment source");
        }
        if (mUsedPowers.size() > sMaximumCollectionSize
            || (!mUsedPowers.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 greater-power ownership");
        std::set<ESM::FormKey> powers;
        for (const auto& power : mUsedPowers)
        {
            power.validate();
            if (!powers.insert(power.mSpell).second)
                throw std::runtime_error("Duplicate TES4 greater-power use history");
        }
        if (mPotionAttributeEffects.size() > sMaximumCollectionSize
            || (!mPotionAttributeEffects.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 potion attribute ownership");
        for (const auto& effect : mPotionAttributeEffects)
            effect.validate();
        if (mWeaponPoisonEffects.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many weapon poison applications");
        for (const auto& effect : mWeaponPoisonEffects) effect.validate();
        if (mTimedMagic.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many active TES4 magic effects");
        for (const auto& effect : mTimedMagic)
            effect.validate();
        if (mMeleeEnchantmentModifiers.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many melee enchantment modifiers");
        std::set<std::tuple<ESM::FormKey, ESM::FormKey, std::uint8_t>> meleeModifiers;
        for (const auto& effect : mMeleeEnchantmentModifiers)
        {
            effect.validate();
            if (effect.mOtherActor == mActor
                || !meleeModifiers.emplace(effect.mEnchantment, effect.mOtherActor, effect.mActorValue).second)
                throw std::runtime_error("Invalid or duplicate melee enchantment modifier owner");
        }
        if (mPotionLightEffects.size() > sMaximumCollectionSize
            || (!mPotionLightEffects.empty() && mOwner != ActorValueOwner::Player))
            throw std::runtime_error("Invalid TES4 potion Light ownership");
        for (const auto& effect : mPotionLightEffects)
            if (!effect.mPotion.isContent() || !effect.mLight.isContent()
                || ESM::FormKey::deserialize(effect.mPotion.serialize()) != effect.mPotion
                || ESM::FormKey::deserialize(effect.mLight.serialize()) != effect.mLight
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mDuration) || effect.mDuration <= 0
                || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0 || effect.mElapsed >= effect.mDuration)
                throw std::runtime_error("Invalid TES4 potion Light source or lifetime");
        if (mMeleeParalysis.size() > sMaximumCollectionSize)
            throw std::runtime_error("TES4 melee paralysis list exceeds the size limit");
        std::set<std::uint64_t> paralysisCauses;
        for (const auto& effect : mMeleeParalysis)
        {
            if (effect.mCauseAction == 0 || !paralysisCauses.insert(effect.mCauseAction).second)
                throw std::runtime_error("Invalid or duplicate TES4 melee paralysis cause");
        }
        try
        {
            for (const auto& effect : mMeleeParalysis)
                effect.mState.validate();
            for (const auto& value : mValues)
                composeActorValue(value, mOwner, mProcess);
            if (mBounty && mOwner == ActorValueOwner::Player)
            {
                auto current = mValues[AV::Bounty];
                current.mBase = mBounty->mNormal;
                composeActorValue(current, mOwner, mProcess);
            }
            if (mReputation)
            {
                composePlayerReferenceCounter(mReputation->mFame, mValues[AV::Fame].mModifiers);
                composePlayerReferenceCounter(mReputation->mInfamy, mValues[AV::Infamy].mModifiers);
            }
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 native actor values: ") + error.what());
        }
    }

    void RuntimeActorBaseOverride::validate() const
    {
        if (mBase.isNull()
            || (mValues.empty() && !mEssential && !mFactions && !mFullName && !mLevel && !mCombatStyle && !mClass)
            || mValues.size() > AV::Count || (mCombatStyle && !mCombatStyle->isNull() && !mCombatStyle->isContent())
            || (mClass && (mKind != ActorBaseKind::Npc || !mBase.isContent() || !mClass->isContent()))
            || (mKind != ActorBaseKind::Npc && mKind != ActorBaseKind::Creature))
            throw std::runtime_error("Invalid TES4 native actor base override");
        std::set<std::uint8_t> seen;
        if (mFactions)
        {
            if (mFactions->size() > sMaximumCollectionSize)
                throw std::runtime_error("TES4 actor base faction list exceeds limit");
            std::set<ESM::FormKey> factions;
            for (const auto& faction : *mFactions)
                if (!faction.mFaction.isContent() || !factions.insert(faction.mFaction).second)
                    throw std::runtime_error("Invalid or duplicate TES4 actor base faction");
        }
        try
        {
            for (const auto& value : mValues)
            {
                const auto shape = prepareActorBaseValueSet(mKind, value.mActorValue, 0);
                if (!shape || shape->mActorValue != value.mActorValue || shape->mValue.index() != value.mValue.index()
                    || !seen.insert(value.mActorValue).second)
                    throw std::invalid_argument("invalid or duplicate base value storage");
                if (const auto* integer = std::get_if<std::int32_t>(&value.mValue))
                {
                    if (prepareActorBaseValueSet(mKind, value.mActorValue, *integer) != value)
                        throw std::invalid_argument("base value exceeds its native storage width");
                }
                else if (!std::isfinite(std::get<float>(value.mValue)))
                    throw std::invalid_argument("nonfinite base value");
            }
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 native actor base override: ") + error.what());
        }
    }

    namespace
    {
        std::set<std::uint32_t> validatePhysicalBodies(const ESM::FormKey& base, const std::string& model,
            const std::string& assetHash, const std::vector<RuntimeRagdollBody>& bodies)
        {
            if (base.isNull() || model.empty() || model.size() > ESM4::ProjectileModelPathBytes
                || model.front() == '/' || model.back() == '/'
                || model.find("//") != std::string::npos
                || std::any_of(model.begin(), model.end(), [](unsigned char c) {
                    return c < 32 || c >= 127 || c == '\\' || c == ':' || (c >= 'A' && c <= 'Z');
                }))
                throw std::runtime_error("Invalid TES4 ragdoll model identity");
            for (std::size_t start = 0; start < model.size();)
            {
                const auto end = model.find('/', start);
                const auto component = std::string_view(model).substr(start,
                    end == std::string::npos ? model.size() - start : end - start);
                if (component == "." || component == "..")
                    throw std::runtime_error("Noncanonical TES4 ragdoll model path");
                if (end == std::string::npos)
                    break;
                start = end + 1;
            }
            if (assetHash.size() != 32 || std::any_of(assetHash.begin(), assetHash.end(), [](char c) {
                    return !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f');
                }) || bodies.empty() || bodies.size() > sMaximumCollectionSize)
                throw std::runtime_error("Invalid TES4 ragdoll asset hash or body count");
            std::optional<std::uint32_t> previous;
            std::set<std::uint32_t> nodes;
            for (const auto& body : bodies)
            {
                if (body.mNativePackedVelocity.has_value() != bodies.front().mNativePackedVelocity.has_value())
                    throw std::runtime_error("Incomplete TES4 packed ragdoll snapshot");
                if (body.mNativeMotion.has_value() != bodies.front().mNativeMotion.has_value())
                    throw std::runtime_error("Incomplete TES4 ragdoll motion snapshot");
                if (body.mNativeMotion && (!body.mNativePackedVelocity
                    || (*body.mNativeMotion != RuntimeRagdollMotion::Dynamic
                        && *body.mNativeMotion != RuntimeRagdollMotion::Keyframed
                        && *body.mNativeMotion != RuntimeRagdollMotion::Fixed)))
                    throw std::runtime_error("Invalid TES4 logical ragdoll motion snapshot");
                if (body.mNativePackedVelocity)
                    for (const auto& vector : {body.mNativePackedVelocity->mLinear, body.mNativePackedVelocity->mAngular})
                        for (float value : vector)
                            if (!std::isfinite(value))
                                throw std::runtime_error("Nonfinite TES4 packed ragdoll velocity");
                if ((previous && body.mRecord <= *previous)
                    || body.mRecord > std::numeric_limits<std::int32_t>::max()
                    || body.mNodeRecord > std::numeric_limits<std::int32_t>::max()
                    || !nodes.insert(body.mNodeRecord).second)
                    throw std::runtime_error("Invalid TES4 ragdoll body identity or order");
                previous = body.mRecord;
                for (float component : body.mRotation)
                    if (!std::isfinite(component))
                        throw std::runtime_error("Nonfinite TES4 ragdoll rotation");
                for (const auto& vector : {body.mPosition, body.mLinearVelocity, body.mAngularVelocity})
                    for (float component : vector)
                        if (!std::isfinite(component))
                            throw std::runtime_error("Nonfinite TES4 ragdoll position or velocity");
                const auto& r = body.mRotation;
                for (unsigned row = 0; row < 3; ++row)
                    for (unsigned other = row; other < 3; ++other)
                    {
                        double dot = 0;
                        for (unsigned column = 0; column < 3; ++column)
                            dot += double(r[row * 3 + column]) * r[other * 3 + column];
                        if (std::abs(dot - (row == other ? 1.0 : 0.0)) > 1e-4)
                            throw std::runtime_error("Nonrigid TES4 ragdoll rotation");
                    }
                const double determinant = double(r[0]) * (double(r[4]) * r[8] - double(r[5]) * r[7])
                    - double(r[1]) * (double(r[3]) * r[8] - double(r[5]) * r[6])
                    + double(r[2]) * (double(r[3]) * r[7] - double(r[4]) * r[6]);
                if (std::abs(determinant - 1.0) > 1e-4)
                    throw std::runtime_error("Improper TES4 ragdoll rotation");
            }
            return nodes;
        }
    }

    void RuntimeLooseWeapon::validate() const
    {
        std::vector<RuntimeRagdollBody> bodies{mBody};
        bodies.insert(bodies.end(), mAdditionalBodies.begin(), mAdditionalBodies.end());
        validatePhysicalBodies(mBase, mModel, mAssetHash, bodies);
        for (const auto& body : bodies)
            if (!body.mNativePackedVelocity || body.mNativeMotion != RuntimeRagdollMotion::Dynamic)
                throw std::runtime_error("Incomplete or invalid TES4 loose item body physics");
        if (!std::isfinite(mPhysicalScale) || mPhysicalScale <= 0)
            throw std::runtime_error("Invalid TES4 loose item physical scale");
        if (mRootLocal)
        {
            RuntimeRagdollBody root;
            root.mRotation = mRootLocal->mRotation;
            root.mPosition = mRootLocal->mPosition;
            validatePhysicalBodies(mBase, mModel, mAssetHash, {root});
            if (!std::isfinite(mRootLocal->mScale) || mRootLocal->mScale <= 0)
                throw std::runtime_error("Invalid TES4 loose weapon root scale");
        }
    }

    void RuntimeActorRagdoll::validate() const
    {
        const auto nodes = validatePhysicalBodies(mBase, mModel, mAssetHash, mBodies);
        if (mWorldRegistration)
        {
            const auto canonical = [](const std::vector<std::uint32_t>& records) {
                return records.size() <= sMaximumCollectionSize
                    && std::all_of(records.begin(), records.end(), [](auto record) {
                        return record <= std::numeric_limits<std::int32_t>::max();
                    }) && std::adjacent_find(records.begin(), records.end(), std::greater_equal<>()) == records.end();
            };
            if (!canonical(mWorldRegistration->mBodies) || !canonical(mWorldRegistration->mConstraints)
                || (!mWorldRegistration->mConstraints.empty() && mWorldRegistration->mBodies.size() < 2))
                throw std::runtime_error("Invalid TES4 World registration order, identity or count");
            for (auto record : mWorldRegistration->mBodies)
            {
                const auto found = std::lower_bound(mBodies.begin(), mBodies.end(), record,
                    [](const auto& body, auto value) { return body.mRecord < value; });
                if (found == mBodies.end() || found->mRecord != record)
                    throw std::runtime_error("Unknown TES4 World registration body");
            }
            for (auto record : mWorldRegistration->mConstraints)
                if (std::any_of(mBodies.begin(), mBodies.end(),
                        [&](const auto& body) { return body.mRecord == record; }))
                    throw std::runtime_error("TES4 World constraint reuses a body record");
        }
        if (mInternalFilters)
        {
            if (mInternalFilters->size() != mBodies.size())
                throw std::runtime_error("Incomplete TES4 internal filter snapshot");
            for (std::size_t i = 0; i < mBodies.size(); ++i)
                if ((*mInternalFilters)[i].mBodyRecord != mBodies[i].mRecord
                    || ((*mInternalFilters)[i].mPackedFilter & 63u) >= 32)
                    throw std::runtime_error("Invalid TES4 internal filter record order or layer");
        }
        if (mNativeBlends)
        {
            if (!mBodies.front().mNativePackedVelocity || !mBodies.front().mNativeMotion
                || mNativeBlends->size() > mBodies.size())
                throw std::runtime_error("Incomplete TES4 native blend snapshot");
            std::optional<std::uint32_t> previousBlend;
            for (const auto& blend : *mNativeBlends)
            {
                if (blend.mRegistration.has_value() != mNativeBlends->front().mRegistration.has_value())
                    throw std::runtime_error("Incomplete TES4 blend registration state");
                const auto body = std::lower_bound(mBodies.begin(), mBodies.end(), blend.mBodyRecord,
                    [](const RuntimeRagdollBody& value, std::uint32_t record) { return value.mRecord < record; });
                if ((previousBlend && blend.mBodyRecord <= *previousBlend)
                    || body == mBodies.end() || body->mRecord != blend.mBodyRecord
                    || !std::isfinite(blend.mHierarchyGain) || !std::isfinite(blend.mVelocityGain))
                    throw std::runtime_error("Invalid TES4 native blend identity, order or gain");
                previousBlend = blend.mBodyRecord;
            }
        }
        if (mNativeControllers)
        {
            if (!mNativeBlends || !mBodies.front().mNativePackedVelocity || !mBodies.front().mNativeMotion
                || mNativeControllers->mBlends.size() > mBodies.size()
                || mNativeControllers->mVelocities.size() > mBodies.size())
                throw std::runtime_error("Incomplete TES4 ragdoll controller snapshot");
            const auto common = [](const PhysicalBlendTiming& timing, const PhysicalBlendClock& clock) {
                for (float value : {timing.mFrequency, timing.mPhase, timing.mStartKey, timing.mStopKey,
                        clock.mStartTime, clock.mPreviousTime, clock.mElapsed})
                    if (!std::isfinite(value))
                        throw std::runtime_error("Nonfinite TES4 ragdoll controller timing or clock");
            };
            std::optional<std::uint32_t> previousController;
            std::set<std::uint32_t> attachments;
            for (const auto& controller : mNativeControllers->mBlends)
            {
                if ((previousController && controller.mRecord <= *previousController)
                    || controller.mRecord > std::numeric_limits<std::int32_t>::max()
                    || !nodes.contains(controller.mAttachedNode) || !attachments.insert(controller.mAttachedNode).second
                    || (controller.mTargetNode && !nodes.contains(*controller.mTargetNode)))
                    throw std::runtime_error("Invalid TES4 authored controller identity or order");
                previousController = controller.mRecord;
                const auto& state = controller.mState;
                common(state.mTiming, state.mClock);
                if (!std::isfinite(state.mCachedGains.mHierarchy) || !std::isfinite(state.mCachedGains.mVelocity)
                    || state.mKeys.size() > sMaximumCollectionSize
                    || (state.mKeys.size() >= 2 && state.mCursor >= state.mKeys.size()))
                    throw std::runtime_error("Invalid TES4 authored controller cache or cursor");
                for (std::size_t i = 0; i < state.mKeys.size(); ++i)
                {
                    const auto& key = state.mKeys[i];
                    if (!std::isfinite(key.mTime) || !std::isfinite(key.mGains.mHierarchy)
                        || !std::isfinite(key.mGains.mVelocity) || (i != 0 && state.mKeys[i - 1].mTime > key.mTime))
                        throw std::runtime_error("Invalid TES4 authored controller key or order");
                }
            }
            previousController.reset();
            for (const auto& controller : mNativeControllers->mVelocities)
            {
                if ((previousController && controller.mAttachedNode <= *previousController)
                    || !nodes.contains(controller.mAttachedNode)
                    || (controller.mTargetNode && !nodes.contains(*controller.mTargetNode)))
                    throw std::runtime_error("Invalid TES4 generated controller identity or order");
                previousController = controller.mAttachedNode;
                const auto& state = controller.mState;
                common(state.mTiming, state.mClock);
                if (state.mTiming.mStartKey > state.mTiming.mStopKey
                    || !std::isfinite(state.mFrameDelta) || state.mFrameDelta < 0
                    || std::any_of(state.mForceVector.begin(), state.mForceVector.end(),
                        [](float value) { return !std::isfinite(value); }))
                    throw std::runtime_error("Invalid TES4 generated controller timing, delta or force");
            }
        }
    }

    void RuntimeActorLife::validate() const
    {
        if (mActor.isNull() || mBase.isNull()
            || (mPhase != ActorLifePhase::Alive && mPhase != ActorLifePhase::Dead
                && mPhase != ActorLifePhase::EssentialUnconscious)
            || !std::isfinite(mRecoveryRemaining) || mRecoveryRemaining < 0
            || (mPhase != ActorLifePhase::EssentialUnconscious && mRecoveryRemaining != 0)
            || (mPhase == ActorLifePhase::Alive && !mKiller.isNull()))
            throw std::runtime_error("Invalid TES4 native actor life state");
    }

    void RuntimeBowState::validate() const
    {
        const auto phase = mProgress.mPhase;
        if (!mActionId || mBowBase.isNull() || mAmmoBase.isNull()
            || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mPlaybackRate) || !std::isfinite(mProgress.mSequenceOffset)
            || phase > BowAnimationPhase::End)
            throw std::runtime_error("Invalid TES4 owned bow playback");
        for (std::size_t i = 0; i < mKeyTimes.size(); ++i)
            if (!std::isfinite(mKeyTimes[i]) || mKeyTimes[i] < 0
                || (i && mKeyTimes[i] < mKeyTimes[i - 1]))
                throw std::runtime_error("Invalid TES4 supported bow key sequence");
        if (mKeyTimes.back() <= mKeyTimes.front()
            || (mReleaseCommitted
                    ? (mAction != ESM4::ProcessAction::AttackRelease || phase < BowAnimationPhase::Release)
                    : (mAction == ESM4::ProcessAction::DrawBow ? phase > BowAnimationPhase::Attach
                                                               : mAction != ESM4::ProcessAction::ArrowAttached
                                  || phase < BowAnimationPhase::Attach || phase > BowAnimationPhase::Release)))
            throw std::runtime_error("Incoherent TES4 bow action and phase");
    }

    void RuntimeMeleeInput::validate() const
    {
        if (!std::isfinite(mHeldSeconds) || mHeldSeconds < 0
            || static_cast<unsigned>(mQueued) > static_cast<unsigned>(MeleeQueuedStrike::Power)
            || (mRequireRelease && (!mInputHeld || mHeldSeconds != 0 || mQueued != MeleeQueuedStrike::None)))
            throw std::runtime_error("Invalid TES4 melee input state");
    }

    static void validateMeleeTiming(const MeleeSequenceTiming& timing, bool capturedPose = false,
        bool cachedHistory = false, bool inactiveUnupdated = false, bool unanchoredRetirement = false,
        bool cancelledPose = false)
    {
        const bool freshCapture = capturedPose && timing.mEasing && timing.mOffset
            && !timing.mEaseStart && !timing.mLastInput;
        // Native cached activation resets offset, and an easing activation also
        // resets easeStart, while retaining prior input/output history until
        // the first manager update. These masks are specific to held caches.
        const bool pendingCache = (cachedHistory
            && (timing.mEasing ? !timing.mEaseStart && (!capturedPose || timing.mOffset)
                : !timing.mOffset))
            || (inactiveUnupdated && timing.mOffset && timing.mEaseStart && !timing.mLastInput)
            || (unanchoredRetirement && !timing.mEasing && !timing.mEaseStart)
            || (cancelledPose && !timing.mEasing && timing.mOffset && !timing.mEaseStart);
        if (!std::isfinite(timing.mEaseEnd) || !std::isfinite(timing.mWeightedTime)
            || !std::isfinite(timing.mOutputTime)
            || (!freshCapture && !pendingCache && (timing.mOffset.has_value() != timing.mEaseStart.has_value()
                || timing.mOffset.has_value() != timing.mLastInput.has_value())))
            throw std::runtime_error("Invalid TES4 melee sequence timing");
        for (const auto value : {timing.mOffset, timing.mEaseStart, timing.mLastInput})
            if (value && !std::isfinite(*value))
                throw std::runtime_error("Nonfinite TES4 melee sequence timing");
    }

    std::int16_t RuntimeMeleeStrike::processAction() const
    {
        if (mKind > MeleeStrikeKind::Counter)
            throw std::runtime_error("Invalid TES4 melee strike kind");
        return mContactCommitted
            ? (mKind == MeleeStrikeKind::Counter ? ESM4::ProcessAction::Block : ESM4::ProcessAction::AttackRelease)
            : ESM4::ProcessAction::AttackWindup;
    }

    static void validateMeleeRetirement(const RuntimeReactionRetirement& retirement);

    void RuntimeMeleeStrike::validate() const
    {
        if (mActionId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos || !std::isfinite(mPlaybackSpeed) || mPlaybackSpeed <= 0
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0
            || static_cast<unsigned>(mKind) > static_cast<unsigned>(MeleeStrikeKind::Counter)
            || static_cast<unsigned>(mOrdinaryPhase) > static_cast<unsigned>(OrdinaryMeleePhase::End))
            throw std::runtime_error("Invalid TES4 melee strike state");
        if (mPowerPhase && (mKind < MeleeStrikeKind::StandingPower
                || static_cast<unsigned>(*mPowerPhase) > static_cast<unsigned>(PowerMeleePhase::End)
                || mOrdinaryPhase != OrdinaryMeleePhase::Start))
            throw std::runtime_error("Invalid TES4 power melee phase");
        // BlockAttack29 shares the three-key phase branch with powers, but
        // lies outside the17..26 weapon-speed correction range.
        if (mKind == MeleeStrikeKind::Counter && (mPlaybackSpeed != 1 || !mPowerPhase || !mSequenceTiming))
            throw std::runtime_error("Invalid TES4 counter protocol or speed");
        if (mKind != MeleeStrikeKind::Counter && (mRetirement || mInactive))
            throw std::runtime_error("Only TES4 counters carry owned strike retirement");
        if (mKind == MeleeStrikeKind::Counter)
        {
            if ((*mPowerPhase == PowerMeleePhase::End) != bool(mRetirement || mInactive)
                || ((mRetirement || mInactive) && (!mSequenceTiming->mOffset || mSequenceTiming->mEasing || mPoseSnapshot)))
                throw std::runtime_error("Invalid TES4 counter retirement ownership");
            if (mRetirement) validateMeleeRetirement(*mRetirement);
        }
        if (mSequenceTiming) validateMeleeTiming(*mSequenceTiming, mPoseSnapshot.has_value());
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (!mSequenceTiming || !mSequenceTiming->mEasing
                || (mSequenceTiming->mEaseStart ? mSequenceTiming->mEaseEnd <= *mSequenceTiming->mEaseStart
                                               : mSequenceTiming->mEaseEnd <= 0))
                throw std::runtime_error("Invalid TES4 strike pose transition");
        }
    }

    void RuntimeMeleeAiIntent::validate() const
    {
        // A null CSTY selects the native default style; it is not a missing
        // combat policy. The content-aware restore checks the winning binding.
        if (mTarget.isNull())
            throw std::runtime_error("Null TES4 melee AI target");
    }

    std::int16_t RuntimeMeleeReaction::processAction() const
    {
        switch (mKind)
        {
            case MeleeReactionKind::BlockHit: return ProcessAction::Block;
            case MeleeReactionKind::Recoil: return ProcessAction::Recoil;
            case MeleeReactionKind::Stagger: return ProcessAction::Stagger;
        }
        throw std::runtime_error("Invalid TES4 melee reaction kind");
    }

    static void validateMeleeRetirement(const RuntimeReactionRetirement& retirement)
    {
        if (!std::isfinite(retirement.mDuration) || retirement.mDuration <= 0
            || (retirement.mStartClock && (!std::isfinite(*retirement.mStartClock)
                || *retirement.mStartClock < 0
                || !std::isfinite(*retirement.mStartClock + retirement.mDuration))))
            throw std::runtime_error("Invalid TES4 melee sequence retirement interval");
    }

    void RuntimeMeleeReaction::validate() const
    {
        (void)processAction();
        if (mContactId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0)
            throw std::runtime_error("Invalid TES4 melee reaction identity or animation");
        validateMeleeTiming(mSequenceTiming, mPoseSnapshot.has_value());
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (!mSequenceTiming.mEasing || mRetirement || mInactive
                || (mSequenceTiming.mEaseStart ? mSequenceTiming.mEaseEnd <= *mSequenceTiming.mEaseStart
                                              : mSequenceTiming.mEaseEnd <= 0))
                throw std::runtime_error("Invalid TES4 reaction pose transition");
        }
        if (mInactive && (mSequenceTiming.mEasing || !mSequenceTiming.mOffset
                || (mRetirement && !mRetirement->mStartClock)))
            throw std::runtime_error("Invalid inactive TES4 melee reaction");
        if (mRetirement)
        {
            validateMeleeRetirement(*mRetirement);
            if (mSequenceTiming.mEasing || !mSequenceTiming.mOffset)
                throw std::runtime_error("Invalid TES4 melee reaction retirement");
        }
    }

    void RuntimeRetiringMeleeSequence::validate() const
    {
        if (mContactId == 0 || mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0 || mSequenceTiming.mEasing)
            throw std::runtime_error("Invalid TES4 retiring melee sequence");
        validateMeleeTiming(mSequenceTiming);
        validateMeleeRetirement(mRetirement);
        if (mRetirement.mStartClock && !mSequenceTiming.mOffset)
            throw std::runtime_error("Uninitialized TES4 retiring sequence with anchored retirement");
    }

    std::uint64_t RuntimePassiveMeleeSequence::cause() const
    {
        if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&mSequence)) return strike->mActionId;
        return std::get<RuntimeMeleeReaction>(mSequence).mContactId;
    }

    std::string_view RuntimePassiveMeleeSequence::group() const
    {
        return std::visit([](const auto& sequence) -> std::string_view { return sequence.mAnimationGroup; }, mSequence);
    }

    void RuntimePassiveMeleeSequence::validate() const
    {
        std::visit([](const auto& sequence) { sequence.validate(); }, mSequence);
        if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&mSequence))
        {
            if (!strike->mSequenceTiming || strike->mRetirement || strike->mInactive)
                throw std::runtime_error("Passive TES4 strike requires a resident native sequence");
        }
        else if (std::get<RuntimeMeleeReaction>(mSequence).mKind == MeleeReactionKind::Stagger)
            throw std::runtime_error("Passive TES4 slot3 cannot contain Stagger slot0");
    }

    void RuntimeHeldBlockSequence::validate() const
    {
        if (mAnimationGroup.empty() || mAnimationGroup.size() > sMaximumStringSize
            || mAnimationGroup.find('\0') != std::string::npos
            || !std::isfinite(mAnimationTime) || mAnimationTime < 0)
            throw std::runtime_error("Invalid TES4 held-block resource or sample");
        const bool pendingHistory = !mRetirement || (!mInactive && !mRetirement->mStartClock);
        // A state3 span can expire before the sequence ever assigns lastInput.
        const bool expiredUnupdated = mInactive && mRetirement && mRetirement->mStartClock
            && mSequenceTiming.mOffset && mSequenceTiming.mEaseStart && !mSequenceTiming.mLastInput;
        validateMeleeTiming(mSequenceTiming, mPoseSnapshot.has_value(), pendingHistory, expiredUnupdated,
            !mInactive && mRetirement && !mRetirement->mStartClock, mInactive && !mRetirement);
        if (mSequenceTiming.mEasing && mSequenceTiming.mEaseEnd <= mSequenceTiming.mEaseStart.value_or(0.f))
            throw std::runtime_error("Invalid TES4 held-block activation interval");
        if (mPoseSnapshot)
        {
            mPoseSnapshot->validate();
            if (mInactive || (!mSequenceTiming.mEasing && !mRetirement)
                || (!mRetirement && mSequenceTiming.mEaseEnd <= mSequenceTiming.mEaseStart.value_or(0.f)))
                throw std::runtime_error("Invalid TES4 held-block pose transition");
        }
        if (mInactive && (mSequenceTiming.mEasing || (mRetirement && !mRetirement->mStartClock)))
            throw std::runtime_error("Invalid inactive TES4 held-block sequence");
        if (mRetirement)
        {
            validateMeleeRetirement(*mRetirement);
            if (mSequenceTiming.mEasing || (mRetirement->mStartClock && !mSequenceTiming.mOffset))
                throw std::runtime_error("Invalid TES4 held-block retirement");
        }
    }

    static void validateHeldBlocks(const std::vector<RuntimeHeldBlockSequence>& sequences,
        const std::vector<RuntimeRetiringMeleeSequence>& legacyRetiring)
    {
        if (sequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 held-block cache entries");
        const auto canonical = [](std::string text) {
            for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            return text;
        };
        std::set<std::string> groups;
        unsigned residents = 0;
        for (const auto& sequence : sequences)
        {
            sequence.validate();
            if (!groups.insert(canonical(sequence.mAnimationGroup)).second || (sequence.resident() && ++residents > 1))
                throw std::runtime_error("Conflicting TES4 held-block cache entries");
        }
        for (const auto& sequence : legacyRetiring)
            if (groups.contains(canonical(sequence.mAnimationGroup)))
                throw std::runtime_error("Duplicated TES4 legacy and held-block cache history");
    }

    void RuntimeFirstPersonMeleeState::validate() const
    {
        validateHeldBlocks(mHeldBlocks, mRetiringSequences);
        if (!std::isfinite(mClock) || mClock < 0)
            throw std::runtime_error("Invalid TES4 first-person melee clock");
        if (mRetiringSequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 first-person retiring sequences");
        for (const auto& sequence : mRetiringSequences) sequence.validate();
        if (mPassiveSequence)
        {
            mPassiveSequence->validate();
            if (mStrike || (mReaction && mReaction->mKind != MeleeReactionKind::Stagger))
                throw std::runtime_error("Conflicting TES4 first-person slot3 ownership");
        }
        if (mStrike)
        {
            mStrike->validate();
            if (!mStrike->mSequenceTiming || mReaction)
                throw std::runtime_error("Invalid TES4 first-person strike ownership");
        }
        if (mReaction)
        {
            mReaction->validate();
            if (mReaction->mInactive && mReaction->mRetirement
                && mClock < static_cast<float>(double(*mReaction->mRetirement->mStartClock)
                    + mReaction->mRetirement->mDuration))
                throw std::runtime_error("Premature TES4 first-person reaction deactivation");
        }
    }

    void RuntimeDodgeView::validate(std::uint16_t group) const
    {
        const auto expected = SequenceGroup::dodgeName(group);
        if (expected.empty() || mGroup != expected
            || !std::isfinite(mTime) || !std::isfinite(mBegin) || !std::isfinite(mEnd)
            || !std::isfinite(mRate) || mRate <= 0 || mBegin < 0 || mEnd <= mBegin
            || mTime < mBegin || mTime > mEnd)
            throw std::runtime_error("Invalid TES4 blocking dodge view");
    }

    void RuntimeBlockingDodge::validate() const
    {
        if (!mActionId) throw std::runtime_error("Missing TES4 dodge action owner");
        mBody.validate(mNativeGroup);
        if (mFirstPerson) mFirstPerson->validate(mNativeGroup);
    }

    void RuntimeMeleeState::validate() const
    {
        if (mDodge)
        {
            mDodge->validate();
            if (mDodge->mFirstPerson && !mFirstPerson)
                throw std::runtime_error("Missing TES4 dodge first-person clock owner");
            const auto occupied = [](const auto& view) {
                return view.mStrike || view.mReaction || view.mPassiveSequence
                    || std::any_of(view.mHeldBlocks.begin(), view.mHeldBlocks.end(),
                        [](const auto& held) { return held.resident(); });
            };
            if (occupied(*this) || (mFirstPerson && occupied(*mFirstPerson)))
                throw std::runtime_error("Conflicting TES4 dodge/action ownership");
        }
        validateHeldBlocks(mHeldBlocks, mRetiringSequences);
        mInput.validate();
        if (mInput.mRequireRelease
            && ((mStrike && mStrike->mKind != MeleeStrikeKind::Counter)
                || (mFirstPerson && mFirstPerson->mStrike && mFirstPerson->mStrike->mKind != MeleeStrikeKind::Counter)))
            throw std::runtime_error("Release-required TES4 melee input owns a Use strike");
        if (mStrike) mStrike->validate();
        if (mAiIntent) mAiIntent->validate();
        if (mReaction) mReaction->validate();
        if (mFirstPerson) mFirstPerson->validate();
        if (mPassiveSequence)
        {
            mPassiveSequence->validate();
            if (mStrike || (mReaction && mReaction->mKind != MeleeReactionKind::Stagger))
                throw std::runtime_error("Conflicting TES4 slot3 ownership");
        }
        if (mRetiringSequences.size() > sMaximumCollectionSize)
            throw std::runtime_error("Too many TES4 retiring melee sequences");
        for (const auto& sequence : mRetiringSequences) sequence.validate();
        if (mStrike && mReaction)
            throw std::runtime_error("TES4 melee strike and reaction cannot own playback together");
        if (mFirstPerson && mFirstPerson->mReaction)
        {
            if (mStrike)
                throw std::runtime_error("TES4 melee strike cannot replace an owned first-person reaction");
            if (mReaction && (mReaction->mContactId != mFirstPerson->mReaction->mContactId
                    || mReaction->mKind != mFirstPerson->mReaction->mKind))
                throw std::runtime_error("Mismatched TES4 body and first-person reaction causes");
        }
        if (mStrike && mFirstPerson && mFirstPerson->mStrike)
        {
            const auto& first = *mFirstPerson->mStrike;
            if (mStrike->mActionId != first.mActionId || mStrike->mKind != first.mKind
                || mStrike->mWeaponBase != first.mWeaponBase || mStrike->mPlaybackSpeed != first.mPlaybackSpeed
                || mStrike->mContactCommitted != first.mContactCommitted)
                throw std::runtime_error("Mismatched TES4 body and first-person strike identity");
        }
    }

    static void validateGetUpBinding(const ESM::FormKey& base, const ESM::FormKey& idle,
        const std::string& actorModel, const std::string& model)
    {
        try
        {
            if (base.isNull() || !idle.isContent()
                || ESM::FormKey::deserialize(base.serialize()) != base
                || ESM::FormKey::deserialize(idle.serialize()) != idle)
                throw std::runtime_error("Invalid native GetUp identity");
            for (const auto* path : {&actorModel, &model})
                if (path->empty() || path->find('\0') != std::string::npos
                    || path->size() >= IdlePathCapacity || std::any_of(path->begin(), path->end(),
                        [](unsigned char c) { return c >= 128; }))
                    throw std::runtime_error("Invalid native GetUp authored C-string path");
            if (!nativeIdleHasFile(model)) throw std::runtime_error("Invalid native GetUp KF model");
        }
        catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
    }

    void RuntimeGetUpPendingRequest::validate() const
    {
        validateGetUpBinding(mBase, mIdle, mActorModel, mModel);
    }

    void RuntimeGetUpIdle::validate() const
    {
        validateGetUpBinding(mBase, mIdle, mActorModel, mModel);
        if (mAssetHash.size() != 32 || std::any_of(mAssetHash.begin(), mAssetHash.end(), [](char c) {
                return !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f'); }))
            throw std::runtime_error("Invalid native GetUp KF identity");
    }

    const RuntimeGetUpIdle& RuntimeGetUpPlayback::requestSelection(std::uint64_t request) const
    {
        for (const auto* slot : getUpSlots(mRequests))
            if (*slot && (*slot)->mIdentity == request)
            {
                if ((*slot)->mStatus == ESM4::IdleStatus::Loading)
                    throw std::invalid_argument("Pending GetUp request has no loaded selection");
                const auto found = mRequestSelections.find(request);
                return found != mRequestSelections.end() ? found->second : mResources.at((*slot)->mResource);
            }
        throw std::invalid_argument("Unknown GetUp request selection");
    }

    void RuntimePhysicalHit::validate() const
    {
        if (!mCauseAction || !std::isfinite(mForce) || !std::isfinite(mStartedHour)
            || mStartedHour < 0 || mStartedHour >= ESM4::HoursPerGameDay
            || std::any_of(mSourcePosition.begin(), mSourcePosition.end(), [](float v) { return !std::isfinite(v); }))
            throw std::runtime_error("Invalid owned physical hit");
    }

    void RuntimeGetUpPlayback::validate(std::optional<float> clock) const
    {
        if (mPhysicalHit) mPhysicalHit->validate();
        if (mResources.size() > sMaximumCollectionSize || mSequences.size() > sMaximumCollectionSize
            || mPendingRequests.size() > getUpSlots(mRequests).size())
            throw std::runtime_error("GetUp graph exceeds collection size limit");
        if (!mNextIdentity || (clock && (!std::isfinite(*clock) || *clock < 0)))
            throw std::runtime_error("Invalid GetUp graph allocation frontier or clock");
        std::set<std::uint64_t> identities, resources, sequences;
        std::map<std::uint64_t, const NativeIdleRequest*> requests;
        const auto identity = [&](std::uint64_t id) {
            if (!id || id >= mNextIdentity || !identities.insert(id).second)
                throw std::runtime_error("Duplicate, null or future GetUp graph identity");
        };
        for (const auto& [id, resource] : mResources) { identity(id); resource.validate(); }
        for (const auto& [id, sequence] : mSequences)
        {
            identity(id);
            if (!clock || !mResources.contains(sequence.mResource))
                throw std::runtime_error("GetUp sequence lacks its resource or actor clock");
            resources.insert(sequence.mResource);
            const auto& state = sequence.mState;
            // Static supported-profile validation. Do not advance a restored
            // sequence or evaluate keys while admitting its stored timing.
            try { validateNativeClampSequenceState(state, sequence.mTransitionFrame, clock); }
            catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
            if (sequence.mTransitionFrame.has_value() != sequence.mPoseSnapshot.has_value())
                throw std::runtime_error("GetUp pose transition lacks its captured pose");
            if (sequence.mPoseSnapshot)
            {
                sequence.mPoseSnapshot->validate();
                if (sequence.mPoseSnapshot->mDestinationFrame != *sequence.mTransitionFrame)
                    throw std::runtime_error("Invalid GetUp captured pose destination");
            }
            if (!sequence.mManaged && !state.mInactive)
                throw std::runtime_error("Detached GetUp sequence is still active");
        }
        const auto reference = [&](std::uint64_t id) {
            if (id && !mSequences.contains(id)) throw std::runtime_error("Dangling GetUp sequence reference");
            if (id) sequences.insert(id);
        };
        for (const auto* slot : getUpSlots(mRequests))
        {
            if (!*slot) continue;
            const auto& request = **slot;
            identity(request.mIdentity);
            requests.emplace(request.mIdentity, &request);
            if (request.mStatus == ESM4::IdleStatus::Loading)
            {
                if (request.mResource || request.mSequence || request.mActorBound
                    || !mPendingRequests.contains(request.mIdentity))
                    throw std::runtime_error("Pending GetUp request lacks its unbound source ownership");
                continue;
            }
            if (request.mStatus < ESM4::IdleStatus::Ready || request.mStatus > ESM4::IdleStatus::Completed
                || !mResources.contains(request.mResource)
                || (request.mStatus == ESM4::IdleStatus::Ready && (request.mSequence || request.mActorBound))
                || (request.mStatus == ESM4::IdleStatus::Playing && (!request.mSequence || !request.mActorBound))
                || (request.mSequence != 0) != request.mActorBound)
                throw std::runtime_error("Unsupported GetUp request lifecycle");
            resources.insert(request.mResource);
            reference(request.mSequence);
            if (request.mSequence && mSequences.at(request.mSequence).mResource != request.mResource)
                throw std::runtime_error("GetUp request and sequence resource differ");
        }
        for (const auto& [id, pending] : mPendingRequests)
        {
            const auto found = requests.find(id);
            if (found == requests.end() || found->second->mStatus != ESM4::IdleStatus::Loading)
                throw std::runtime_error("Dangling or loaded pending GetUp request");
            pending.validate();
        }
        for (const auto& [id, selection] : mRequestSelections)
        {
            const auto found = requests.find(id);
            if (found == requests.end() || found->second->mStatus == ESM4::IdleStatus::Loading)
                throw std::runtime_error("Dangling or pending loaded GetUp request selection");
            selection.validate();
            const auto& resource = mResources.at(found->second->mResource);
            if (selection.mBase != resource.mBase || selection.mAssetHash != resource.mAssetHash
                || nativeIdleResourceKey(selection.mModel) != nativeIdleResourceKey(resource.mModel))
                throw std::runtime_error("GetUp request selection differs from its loaded resource");
        }
        for (auto id : {mCachedSequence, mResidentSequence, mActionSequence}) reference(id);
        if (mCachedSequence && !mSequences.at(mCachedSequence).mManaged)
            throw std::runtime_error("GetUp cache references detached sequence");
        if (mResidentSequence)
        {
            const auto& sequence = mSequences.at(mResidentSequence);
            if (!sequence.mManaged || sequence.mState.mInactive || sequence.mState.mRetirement)
                throw std::runtime_error("Invalid resident GetUp sequence");
        }
        if (resources.size() != mResources.size()) throw std::runtime_error("Unowned GetUp resource");
        for (const auto& [id, sequence] : mSequences)
            if (!sequence.mManaged && !sequences.contains(id))
                throw std::runtime_error("Unowned detached GetUp sequence");
    }

    void RuntimeState::validate() const
    {
        try { mNativeCrime.validate(); }
        catch (const std::invalid_argument& error)
        { throw std::runtime_error(std::string("Invalid native crime contracts: ") + error.what()); }
        if (mVersion < SaveVersion::CrimeContracts && mNativeCrime != CrimeStateContracts{})
            throw std::runtime_error("Native crime contracts require runtime schema42");
        if (mVersion == SaveVersion::CrimeContracts)
            for (const auto& incident : mNativeCrime.mIncidents)
            {
                const double delta = incident.mOutcome.mBountyDelta;
                if (std::trunc(delta) != delta || (delta == 0 && std::signbit(delta))
                    || delta < std::numeric_limits<std::int32_t>::min()
                    || delta > std::numeric_limits<std::int32_t>::max())
                    throw std::runtime_error("Fractional or unrepresentable crime bounty delta requires schema43");
            }
        if (mNativeCrime.mActionRetentionFloor > mPhysicalActions.mNext)
            throw std::runtime_error("Crime retention floor exceeds the issued action domain");
        for (const auto& incident : mNativeCrime.mIncidents)
        {
            if (mVersion < SaveVersion::OutstandingBounty
                && incident.mRequest.mOffense == CrimeOffense::OutstandingBounty)
                throw std::runtime_error("Collection of an outstanding bounty requires schema136");
            const auto action = incident.mRequest.mAction;
            if (action >= mPhysicalActions.mNext)
                throw std::runtime_error("Crime incident has an unissued causal action");
            if (incident.mOutcome.mConsequencesCommitted
                && std::find(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end(), action)
                    != mPhysicalActions.mPending.end())
                throw std::runtime_error("Committed crime retains a pending causal action");
        }
        if (mVersion < 1 || mVersion > CurrentRuntimeStateVersion)
            throw std::runtime_error("Unsupported TES4 runtime-state version " + std::to_string(mVersion));
        if (mProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("TES4 runtime state requires the Oblivion game profile");
        if (mNativePlayerBowTimer)
        {
            if (mVersion < SaveVersion::PlayerBowTimer || !std::isfinite(*mNativePlayerBowTimer))
                throw std::runtime_error("Invalid native Player bow timer version or value");
        }
        if (mNativePhysicalBlendTimeCache)
        {
            if (mVersion < SaveVersion::BlendTimeCache)
                throw std::runtime_error("Native physical cache requires runtime schema36");
            const auto& cache = *mNativePhysicalBlendTimeCache;
            for (float value : {cache.mStopKey, cache.mStartKey, cache.mKeyTime, cache.mResult})
                if (!std::isfinite(value))
                    throw std::runtime_error("Nonfinite native physical cache state");
        }
        if (mVersion < SaveVersion::CombatRandomState && mCombatRngState != 1)
            throw std::runtime_error("Native combat random state requires runtime schema27");
        if (mNextDynamicSerial == 0)
            throw std::runtime_error("TES4 runtime-state dynamic serial must be non-zero");
        if (!validCalendar(CalendarInstant{ mClock.mYear, mClock.mMonth, mClock.mDay, mClock.mHour })
            || !std::isfinite(mClock.mTimeScale))
            throw std::runtime_error("TES4 runtime-state clock is not finite");
        const auto checkSize = [](std::size_t size, std::string_view name) {
            if (size > sMaximumCollectionSize)
                throw std::runtime_error("TES4 runtime-state " + std::string(name) + " exceeds the size limit");
        };
        checkSize(mContent.size(), "content list");
        checkSize(mPlayer.mActorValues.size(), "player actor-value list");
        checkSize(mPlayer.mInventory.size(), "player inventory");
        checkSize(mGlobals.size(), "global list");
        checkSize(mReferences.size(), "reference list");
        checkSize(mScriptInstances.size(), "script instance list");
        checkSize(mQuests.size(), "quest list");
        checkSize(mSpokenDialogueInfos.size(), "spoken dialogue INFO list");
        if (mVersion < SaveVersion::SpokenDialogue && !mSpokenDialogueInfos.empty())
            throw std::runtime_error("Spoken dialogue history requires runtime schema64");
        for (const auto& info : mSpokenDialogueInfos)
            if (info.isNull() || ESM::FormKey::deserialize(info.serialize()) != info)
                throw std::runtime_error("Invalid spoken dialogue INFO identity");
        checkSize(mPlayerScriptedAbilities.size(), "player scripted abilities");
        if (mVersion < SaveVersion::ScriptedAbilities && !mPlayerScriptedAbilities.empty())
            throw std::runtime_error("Player scripted abilities require runtime schema 114");
        for (const auto& spell : mPlayerScriptedAbilities)
            if (!spell.isContent() || ESM::FormKey::deserialize(spell.serialize()) != spell)
                throw std::runtime_error("Invalid player scripted ability identity");
        checkSize(mPlayerSpellOverrides.size(), "player spell overrides");
        if (mVersion < SaveVersion::PlayerSpellOverrides && !mPlayerSpellOverrides.empty())
            throw std::runtime_error("Player spell overrides require runtime schema 118");
        for (const auto& [spell, known] : mPlayerSpellOverrides)
        {
            const bool crafted = mVersion >= SaveVersion::TimedMagic && known && generatedMagicSource(spell);
            if ((!spell.isContent() && !crafted) || ESM::FormKey::deserialize(spell.serialize()) != spell)
                throw std::runtime_error("Invalid player spell override identity");
        }
        checkSize(mQuestBookFlags.size(), "quest book overrides");
        if (mVersion < SaveVersion::QuestBookFlags && !mQuestBookFlags.empty())
            throw std::runtime_error("Quest book overrides require runtime schema 110");
        for (const auto& [base, flag] : mQuestBookFlags)
            if (!base.isContent() || ESM::FormKey::deserialize(base.serialize()) != base)
                throw std::runtime_error("Invalid quest book identity");
        if (mVersion < SaveVersion::HiddenQuestItems && mHidePlayerQuestItems)
            throw std::runtime_error("Hidden quest items require runtime schema 138");
        checkSize(mItemValues.size(), "item value overrides");
        if (mVersion < SaveVersion::ItemValues && !mItemValues.empty())
            throw std::runtime_error("Item value overrides require runtime schema 137");
        for (const auto& [base, value] : mItemValues)
            if (!base.isContent() || ESM::FormKey::deserialize(base.serialize()) != base || value < 0)
                throw std::runtime_error("Invalid item value override");
        checkSize(mCellPublicFlags.size(), "cell public overrides");
        if (mVersion < SaveVersion::CellPublicFlags && !mCellPublicFlags.empty())
            throw std::runtime_error("Cell public overrides require runtime schema 116");
        for (const auto& [cell, flag] : mCellPublicFlags)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell)
                throw std::runtime_error("Invalid cell public override identity");
        checkSize(mCellDisplayNames.size(), "cell display name overrides");
        if (mVersion < SaveVersion::CellDisplayNames && !mCellDisplayNames.empty())
            throw std::runtime_error("Cell display name overrides require runtime schema 139");
        for (const auto& [cell, name] : mCellDisplayNames)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell
                || name.size() > sMaximumStringSize || name.find('\0') != std::string::npos)
                throw std::runtime_error("Invalid cell display name override");
        checkSize(mCellOwners.size(), "cell owner overrides");
        if (mVersion < SaveVersion::CellOwners && !mCellOwners.empty())
            throw std::runtime_error("Cell owner overrides require runtime schema 127");
        for (const auto& [cell, owner] : mCellOwners)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell
                || !owner.isContent() || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid cell owner override identity");
        checkSize(mPendingInteriorResets.size(), "pending interior resets");
        if (mVersion < SaveVersion::InteriorResets && !mPendingInteriorResets.empty())
            throw std::runtime_error("Pending interior resets require runtime schema 128");
        for (const auto& cell : mPendingInteriorResets)
            if (!cell.isContent() || ESM::FormKey::deserialize(cell.serialize()) != cell)
                throw std::runtime_error("Invalid pending interior reset identity");
        checkSize(mPlayerFactionFlags.size(), "player faction flags");
        if (mVersion < SaveVersion::PlayerFactionFlags && !mPlayerFactionFlags.empty())
            throw std::runtime_error("Player faction flags require runtime schema 123");
        for (const auto& [faction, flags] : mPlayerFactionFlags)
            if (!faction.isContent() || ESM::FormKey::deserialize(faction.serialize()) != faction
                || (flags & ~PlayerFactionFlagMask))
                throw std::runtime_error("Invalid player faction flags");
        checkSize(mPackageWaiting.size(), "package waiting overrides");
        if (mVersion < SaveVersion::PackageWaiting && !mPackageWaiting.empty())
            throw std::runtime_error("Package waiting overrides require runtime schema91");
        for (const auto& [key, waiting] : mPackageWaiting)
            if (!key.isContent() || ESM::FormKey::deserialize(key.serialize()) != key)
                throw std::runtime_error("Invalid package waiting identity");
        checkSize(mActorAi.size(), "actor AI list");
        checkSize(mDailyPackageCompletions.size(), "daily package completion list");
        if (mVersion < SaveVersion::DailyPackageHistory && !mDailyPackageCompletions.empty())
            throw std::runtime_error("Daily package completions require runtime schema89");
        checkSize(mPathPoints.size(), "path-point overlay list");
        checkSize(mCompanions.size(), "companion relation list");
        checkSize(mMounts.size(), "mount relation list");
        checkSize(mDetectionVectors.size(), "detection vector list");
        checkSize(mPendingPackageDone.size(), "pending package completion list");
        checkSize(mPhysicalActions.mPending.size(), "pending physical action list");
        checkSize(mPhysicalActionOwners.size(), "physical action owner list");
        checkSize(mNativeMeleeStates.size(), "native melee state list");
        checkSize(mNativeBowStates.size(), "native bow state list");
        checkSize(mNativeAnimationClocks.size(), "native animation clock list");
        checkSize(mNativeActorValues.size(), "native actor-value list");
        checkSize(mNativeActorBases.size(), "native actor-base list");
        if (mVersion < SaveVersion::ActorBases && !mNativeActorBases.empty())
            throw std::runtime_error("TES4 native actor base overrides require runtime-state version 11");
        std::set<ESM::FormKey> overriddenBases;
        for (const auto& base : mNativeActorBases)
        {
            base.validate();
            if (mVersion < SaveVersion::EssentialOverrides && base.mEssential)
                throw std::runtime_error("Essential base overrides require runtime-state version84");
            if (mVersion < SaveVersion::ActorNameAndLevel && (base.mFullName || base.mLevel))
                throw std::runtime_error("Actor name and level overrides require runtime-state version 108");
            if (mVersion < SaveVersion::CombatStyleOverrides && base.mCombatStyle)
                throw std::runtime_error("Actor combat style overrides require runtime-state version 129");
            if (mVersion < SaveVersion::ClassOverrides && base.mClass)
                throw std::runtime_error("Actor class overrides require runtime-state version 131");
            if (mVersion < SaveVersion::FactionOverrides && base.mFactions)
                throw std::runtime_error("Faction base overrides require runtime-state version90");
            if (!overriddenBases.insert(base.mBase).second)
                throw std::runtime_error("Duplicate TES4 native actor base override");
        }
        if (mVersion < SaveVersion::ActorValues && !mNativeActorValues.empty())
            throw std::runtime_error("TES4 runtime-state versions before 9 cannot contain native actor values");
        std::map<ESM::FormKey, ESM::FormKey> actorBases;
        std::set<ESM::FormKey> phantomTrapOwners;
        for (const auto& reference : mReferences)
        {
            actorBases.emplace(reference.mKey, reference.mBase);
            if (!mNativeTrapContacts.empty() && reference.mEnabled && !reference.mDeleted)
            {
                const auto type = reference.mCustomState.find("record_type");
                const auto* value = type == reference.mCustomState.end()
                    ? nullptr : std::get_if<std::int64_t>(&type->second);
                const auto marker = reference.mCustomState.find("native.trap.phantom");
                const auto* phantom = marker == reference.mCustomState.end() ? nullptr : std::get_if<bool>(&marker->second);
                if (value && (*value == ESM::REC_FLOR4 || (*value == ESM::REC_ACTI4 && phantom && *phantom)))
                    phantomTrapOwners.insert(reference.mKey);
            }
        }
        checkSize(mIgnoreFriendlyHits.size(), "ignore-friendly-hits map");
        if (mVersion < SaveVersion::IgnoreFriendlyHits && !mIgnoreFriendlyHits.empty())
            throw std::runtime_error("Reference friendly-hit flags require runtime schema65");
        for (const auto& [key, ignored] : mIgnoreFriendlyHits)
        {
            if (key.isNull() || ESM::FormKey::deserialize(key.serialize()) != key || runtimeReferenceKey(key) != key
                || (key.isDynamic() && key != mPlayer.mReference
                    && !actorBases.contains(key)))
                throw std::runtime_error("Invalid or dangling friendly-hit reference identity");
        }

        std::map<ESM::FormKey, ESM::FormKey> nativeActors;
        for (const auto& actor : mNativeActorValues)
        {
            actor.validate();
            if (mVersion < SaveVersion::FireWeakness && !actor.mFireWeakness.empty())
                throw std::runtime_error("Timed fire weakness requires schema113");
            if (mVersion < SaveVersion::SpellChameleon && !actor.mSpellChameleon.empty())
                throw std::runtime_error("Timed spell Chameleon requires schema119");
            if (mVersion < SaveVersion::Buoyancy && actor.mBuoyancy)
                throw std::runtime_error("Buoyancy requires schema120");
            if (mVersion < SaveVersion::FrostShell && actor.mFrostShell)
                throw std::runtime_error("Frost Shell requires schema121");
            if (mVersion < SaveVersion::FortifyEffects && !actor.mFortifyEffects.empty())
                throw std::runtime_error("Timed Fortify effects require schema124");
            if (mVersion < SaveVersion::MeleeEnchantments && !actor.mMeleeEnchantmentModifiers.empty())
                throw std::runtime_error("Timed melee enchantments require TES4 runtime v117");
            if (mVersion < SaveVersion::TimedMagic && !actor.mTimedMagic.empty())
                throw std::runtime_error("TES4 magic effects require runtime schema 134");
            if (mVersion < SaveVersion::TimedWeaponPoison && !actor.mWeaponPoisonEffects.empty())
                throw std::runtime_error("Timed weapon poison requires schema105");
            if (mVersion < SaveVersion::PotionLight && !actor.mPotionLightEffects.empty())
                throw std::runtime_error("TES4 potion Light requires schema99");
            if (mVersion < SaveVersion::UsedPowers && !actor.mUsedPowers.empty())
                throw std::runtime_error("TES4 greater-power history requires runtime-state version95");
            if (mVersion < SaveVersion::PotionAttributes && !actor.mPotionAttributeEffects.empty())
                throw std::runtime_error("TES4 potion attributes require schema94");
            if (mVersion < SaveVersion::ScrollChameleon && !actor.mScrollChameleon.empty())
                throw std::runtime_error("TES4 scroll Chameleon requires schema93");
            if (mVersion < SaveVersion::IngredientEndurance)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue == AV::Endurance)
                        throw std::runtime_error("TES4 ingredient Endurance restoration requires schema102");
            if (mVersion < SaveVersion::IngredientTarget)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue != AV::Fatigue)
                        throw std::runtime_error("TES4 ingredient Health drain requires schema100");
            if (mVersion < SaveVersion::IngredientPotency)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mMagnitude != IngredientFatigueMagnitude || effect.mDuration != IngredientFatigueDuration)
                        throw std::runtime_error("TES4 resolved ingredient potency requires schema98");
            if (mVersion < SaveVersion::IngredientRestoration && !actor.mIngredientRestoration.empty())
                throw std::runtime_error("TES4 ingredient restoration requires schema92");
            if (mVersion < SaveVersion::MeleeParalysis && !actor.mMeleeParalysis.empty())
                throw std::runtime_error("TES4 melee paralysis ownership requires schema70");
            for (const auto& effect : actor.mMeleeParalysis)
                if (effect.mCauseAction >= mPhysicalActions.mNext
                    || std::find(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end(),
                        effect.mCauseAction) != mPhysicalActions.mPending.end())
                    throw std::runtime_error("TES4 melee paralysis requires a committed contact cause");
            if (actor.mReputation && (mVersion < SaveVersion::Reputation || mPlayer.mActorValues.contains("infamy")))
                throw std::runtime_error("Owned Player reputation requires schema46 and no legacy Infamy authority");
            if (mVersion < SaveVersion::Bounty && (actor.mBounty || actor.mPlayerInShiveringIsles))
                throw std::runtime_error("Owned crime gold requires schema44");
            if (mVersion < SaveVersion::AlertState && actor.mProcessAlerted)
                throw std::runtime_error("Native process alert requires runtime schema82");
            if (mVersion < SaveVersion::ProcessAction && actor.mProcessAction)
                throw std::runtime_error("TES4 native action code requires runtime-state version 26");
            if (mVersion < SaveVersion::KnockedState && actor.mProcessKnockedState)
                throw std::runtime_error("TES4 native knocked byte requires runtime-state version 25");
            if (mVersion < SaveVersion::PlayerFormValues && actor.mPlayerFormValues)
                throw std::runtime_error("TES4 player form values require runtime-state version 10");
            if (mVersion < SaveVersion::PassiveAbilities && actor.mPassiveAbilities)
                throw std::runtime_error("TES4 passive ability ownership requires runtime-state version 18");
            if (mVersion < SaveVersion::LeveledContactSpells && actor.mLeveledContactSpells)
                throw std::runtime_error("TES4 leveled contact spell ownership requires runtime-state version 79");
            if (mVersion < SaveVersion::PassiveSpellType && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    if (ability.mSpellType != ESM4::SpellData::Ability)
                        throw std::runtime_error("TES4 disease ownership requires runtime-state version 78");
            if (mVersion < SaveVersion::InitialAbilityMagnitude && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    for (const auto& effect : ability.mEffects)
                        if (effect.mInitialMagnitude)
                            throw std::runtime_error("TES4 passive initial magnitude requires runtime-state version 19");
            if (mVersion < SaveVersion::NonPlayerHealth && actor.mNonPlayerFormHealth)
                throw std::runtime_error("TES4 nonplayer form Health requires runtime-state version 17");
            if (!nativeActors.emplace(actor.mActor, actor.mBase).second)
                throw std::runtime_error("Duplicate TES4 native actor-value identity");
            const bool player = actor.mActor == mPlayer.mReference;
            if ((actor.mOwner == ActorValueOwner::Player) != player)
                throw std::runtime_error("TES4 native actor-value player identity mismatch");
            if (!player)
            {
                const auto reference = actorBases.find(actor.mActor);
                if (reference == actorBases.end() || reference->second != actor.mBase)
                    throw std::runtime_error("Dangling or mismatched TES4 native actor-value reference");
            }
        }
        checkSize(mFactionReactions.size(), "faction reaction map");
        if (mVersion < SaveVersion::FactionReactions && !mFactionReactions.empty())
            throw std::runtime_error("Faction reactions require runtime schema81");
        for (const auto& [pair, value] : mFactionReactions)
            for (const auto& faction : {pair.first, pair.second})
                if (!faction.isContent() || ESM::FormKey::deserialize(faction.serialize()) != faction)
                    throw std::runtime_error("Invalid faction reaction identity");
        checkSize(mDispositionModifiers.size(), "disposition modifier map");
        if (mVersion < SaveVersion::DispositionModifiers && !mDispositionModifiers.empty())
            throw std::runtime_error("Disposition modifiers require runtime schema66");
        for (const auto& [pair, value] : mDispositionModifiers)
            for (const auto& actor : {pair.first, pair.second})
                if (!nativeActors.contains(actor) || runtimeReferenceKey(actor) != actor
                    || ESM::FormKey::deserialize(actor.serialize()) != actor)
                    throw std::runtime_error("Invalid or dangling disposition actor identity");
        checkSize(mFriendHitCounters.size(), "friend-hit owner map");
        if (mVersion < SaveVersion::FriendHitCounters && !mFriendHitCounters.empty())
            throw std::runtime_error("Friend-hit counters require runtime schema67");
        for (const auto& [owner, entries] : mFriendHitCounters)
        {
            if (!nativeActors.contains(owner) || runtimeReferenceKey(owner) != owner
                || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid or dangling friend-hit owner identity");
            checkSize(entries.size(), "friend-hit entry list");
            for (const auto& entry : entries)
                if (!nativeActors.contains(entry.mTarget) || runtimeReferenceKey(entry.mTarget) != entry.mTarget
                    || ESM::FormKey::deserialize(entry.mTarget.serialize()) != entry.mTarget
                    || !std::isfinite(entry.mElapsed))
                    throw std::runtime_error("Invalid friend-hit target or timer");
        }
        checkSize(mCombatControllers.size(), "combat-controller owner map");
        if (mVersion < SaveVersion::CombatControllers && !mCombatControllers.empty())
            throw std::runtime_error("Combat controllers require runtime schema68");
        for (const auto& [owner, entries] : mCombatControllers)
        {
            if (!nativeActors.contains(owner) || runtimeReferenceKey(owner) != owner
                || (mVersion < SaveVersion::PlayerCombatController && owner == mPlayer.mReference)
                || ESM::FormKey::deserialize(owner.serialize()) != owner)
                throw std::runtime_error("Invalid or dangling combat-controller owner identity");
            checkSize(entries.size(), "combat-controller target list");
            for (const auto& entry : entries)
                if (!nativeActors.contains(entry.mTarget) || entry.mTarget == owner
                    || runtimeReferenceKey(entry.mTarget) != entry.mTarget
                    || ESM::FormKey::deserialize(entry.mTarget.serialize()) != entry.mTarget)
                    throw std::runtime_error("Invalid combat-controller target identity");
            try { (void)CombatControllerTargets(entries); }
            catch (const std::invalid_argument& error) { throw std::runtime_error(error.what()); }
        }
        checkSize(mNativeActorUpdateTimes.size(), "native actor update time map");
        if (mVersion < SaveVersion::ActorClocks && (mNativeActorManagerTime != 0.f || !mNativeActorUpdateTimes.empty()))
            throw std::runtime_error("TES4 native actor clocks require runtime-state version 16");
        if (!std::isfinite(mNativeActorManagerTime) || mNativeActorManagerTime > ESM4::ActorClockLimitSeconds)
            throw std::runtime_error("Invalid TES4 native actor manager time");
        for (const auto& [actor, time] : mNativeActorUpdateTimes)
            if (!nativeActors.contains(actor) || !std::isfinite(time) || time > ESM4::ActorClockLimitSeconds)
                throw std::runtime_error("Invalid or dangling TES4 native actor update time");
        checkSize(mNativeActorBreath.size(), "native actor breath map");
        if (mVersion < SaveVersion::ActorBreath && !mNativeActorBreath.empty())
            throw std::runtime_error("TES4 native actor breath requires runtime-state version 14");
        for (const auto& [actor, remaining] : mNativeActorBreath)
            if (!nativeActors.contains(actor) || !std::isfinite(remaining))
                throw std::runtime_error("Invalid or dangling TES4 native actor breath");
        checkSize(mNativeDeathCounts.size(), "native death count map");
        if (mVersion < SaveVersion::DeathCounts && !mNativeDeathCounts.empty())
            throw std::runtime_error("TES4 native death counts require runtime-state version 13");
        for (const auto& [base, count] : mNativeDeathCounts)
            if (base.isNull())
                throw std::runtime_error("Invalid TES4 native death count base");
        checkSize(mNativeActorLife.size(), "native actor life list");
        checkSize(mPendingDeathEvents.size(), "pending death event list");
        if (mVersion < SaveVersion::ActorLife && (!mNativeActorLife.empty() || !mPendingDeathEvents.empty() || mNextDeathEvent != 1))
            throw std::runtime_error("TES4 native actor lifecycle requires runtime-state version 12");
        if (mNextDeathEvent == 0)
            throw std::runtime_error("Invalid TES4 next death event identity");
        const auto knownSource = [&](const ESM::FormKey& source) {
            return source.isNull() || source == mPlayer.mReference || actorBases.contains(source);
        };
        std::map<ESM::FormKey, const RuntimeActorLife*> lives;
        for (const auto& life : mNativeActorLife)
        {
            life.validate();
            if (!lives.emplace(life.mActor, &life).second)
                throw std::runtime_error("Duplicate TES4 native actor life identity");
            const auto reference = actorBases.find(life.mActor);
            if ((life.mActor != mPlayer.mReference && (reference == actorBases.end() || reference->second != life.mBase))
                || !knownSource(life.mKiller))
                throw std::runtime_error("Dangling or mismatched TES4 native actor life reference");
            const auto values = nativeActors.find(life.mActor);
            if (values != nativeActors.end() && values->second != life.mBase)
                throw std::runtime_error("TES4 native actor life and value base conflict");
        }
        checkSize(mNativeCombatEngagements.size(), "native combat engagement set");
        for (const auto& reference : mReferences)
            if (reference.mActorDrawState)
            {
                if (mVersion < SaveVersion::DrawState)
                    throw std::runtime_error("TES4 native actor draw state requires runtime-state version 29");
                if (static_cast<std::uint8_t>(*reference.mActorDrawState)
                    > static_cast<std::uint8_t>(ActorDrawState::Spell))
                    throw std::runtime_error("Invalid TES4 native actor draw state");
                const auto values = nativeActors.find(reference.mKey);
                const auto life = lives.find(reference.mKey);
                if (reference.mKey == mPlayer.mReference || values == nativeActors.end()
                    || values->second != reference.mBase || life == lives.end()
                    || life->second->mBase != reference.mBase)
                    throw std::runtime_error("Dangling or mismatched TES4 native actor draw state owner");
            }
        if (mVersion < SaveVersion::CombatEngagements && !mNativeCombatEngagements.empty())
            throw std::runtime_error("TES4 native combat engagements require runtime-state version 15");
        for (const auto& [first, second] : mNativeCombatEngagements)
        {
            const auto activeActor = [&](const ESM::FormKey& actor) {
                const auto life = lives.find(actor);
                return nativeActors.contains(actor) && life != lives.end()
                    && life->second->mPhase != ActorLifePhase::Dead;
            };
            if (!(first < second) || !activeActor(first) || !activeActor(second))
                throw std::runtime_error("Invalid, dangling or terminal TES4 combat engagement");
        }
        for (const auto& reference : mReferences)
            if (const auto life = lives.find(reference.mKey); life != lives.end())
                if (const auto old = reference.mCustomState.find("obscript.dead"); old != reference.mCustomState.end())
                {
                    const auto* dead = std::get_if<bool>(&old->second);
                    if (!dead || *dead != (life->second->mPhase == ActorLifePhase::Dead))
                        throw std::runtime_error("TES4 native actor life conflicts with legacy obscript.dead");
                }
        std::uint64_t previousEvent = 0;
        for (const auto& event : mPendingDeathEvents)
        {
            if (event.mId <= previousEvent || event.mId >= mNextDeathEvent || !lives.contains(event.mActor)
                || !knownSource(event.mKiller))
                throw std::runtime_error("Invalid TES4 pending death event identity, order or reference");
            if (event.mSoulTrapped && (mVersion < SaveVersion::CapturedSouls || event.mActor == mPlayer.mReference))
                throw std::runtime_error("Invalid pending soul trap");
            previousEvent = event.mId;
        }
        if (mVersion < SaveVersion::PhysicalActions && mPhysicalActions != ActionLedgerState{})
            throw std::runtime_error("TES4 runtime-state versions before 8 cannot contain physical actions");
        try
        {
            ActionLedger{}.restore(mPhysicalActions);
        }
        catch (const std::invalid_argument& error)
        {
            throw std::runtime_error(std::string("Invalid TES4 physical actions: ") + error.what());
        }
        if (mVersion < SaveVersion::PhysicalActionOwners && !mPhysicalActionOwners.empty())
            throw std::runtime_error("TES4 physical action owners require runtime-state version 20");
        const std::set<std::uint64_t> pendingActions(mPhysicalActions.mPending.begin(), mPhysicalActions.mPending.end());
        for (const auto& [id, actor] : mPhysicalActionOwners)
        {
            const auto life = lives.find(actor);
            if (!pendingActions.contains(id) || !nativeActors.contains(actor) || life == lives.end()
                || life->second->mPhase != ActorLifePhase::Alive)
                throw std::runtime_error("Invalid, dangling or incapacitated TES4 physical action owner");
        }
        if (mVersion < SaveVersion::MeleeStates && !mNativeMeleeStates.empty())
            throw std::runtime_error("TES4 melee state requires runtime-state version 21");
        if (mVersion < SaveVersion::AnimationClocks && !mNativeAnimationClocks.empty())
            throw std::runtime_error("TES4 animation clocks require runtime-state version23");
        if (mNativeMovement)
        {
            if (mVersion < SaveVersion::ActorMovement)
                throw std::runtime_error("TES4 actor movement requires runtime-state version62");
            checkSize(mNativeMovement->mActors.size(), "native actor movement list");
            for (const auto& [actor, movement] : mNativeMovement->mActors)
            {
                movement.validate();
                if (mVersion < SaveVersion::AdjustedPosition && movement.mPositionAdjusted)
                    throw std::runtime_error("TES4 mechanics position adjustment requires version63");
                const auto owner = nativeActors.find(actor);
                if (owner == nativeActors.end() || owner->second != movement.mBase
                    || !knownSource(movement.mStandingOn) || movement.mStandingOn == actor)
                    throw std::runtime_error("Dangling or mismatched TES4 actor movement binding");
            }
        }
        checkSize(mNativeActorKnockback.size(), "native actor knockback list");
        if (mNativePlayerFurniture)
        {
            const auto& seat = *mNativePlayerFurniture;
            const auto reference = std::find_if(mReferences.begin(), mReferences.end(), [&](const auto& ref) {
                return ref.mKey == seat.mReference;
            });
            const auto validHash = [](const std::string& hash) {
                return hash.size() == 32 && std::all_of(hash.begin(), hash.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                });
            };
            if (mVersion < SaveVersion::PlayerFurniture || !seat.mReference.isContent() || !seat.mBase.isContent()
                || seat.mCell != mPlayer.mCell || reference == mReferences.end() || reference->mBase != seat.mBase
                || reference->mCell != seat.mCell || !reference->mEnabled || reference->mDeleted
                || seat.mMarker >= ESM4::FurnitureMarker::Count || seat.mPhase < ESM4::FurnitureMarker::Enter
                || seat.mPhase > ESM4::FurnitureMarker::Leave || !std::isfinite(seat.mElapsed) || seat.mElapsed < 0
                || seat.mElapsed > 120 || !std::isfinite(seat.mLookYaw) || !std::isfinite(seat.mScale)
                || seat.mScale <= 0 || seat.mActorModel.empty() || !validHash(seat.mModelHash)
                || !std::all_of(seat.mClipHashes.begin(), seat.mClipHashes.end(), validHash))
                throw std::runtime_error("Invalid Player furniture owner or lifecycle");
            for (unsigned i = 0; i < 3; ++i)
                if (!std::isfinite(seat.mPlacement.pos[i]) || !std::isfinite(seat.mPlacement.rot[i])
                    || seat.mPlacement.pos[i] != reference->mPosition.pos[i]
                    || seat.mPlacement.rot[i] != reference->mPosition.rot[i])
                    throw std::runtime_error("Player furniture placement changed");
        }
        checkSize(mNativeLooseWeapons.size(), "native loose weapon list");
        if (mVersion < SaveVersion::LooseWeapons && !mNativeLooseWeapons.empty())
            throw std::runtime_error("TES4 loose weapon physics requires runtime-state version53");
        for (const auto& [reference, weapon] : mNativeLooseWeapons)
        {
            weapon.validate();
            if (mVersion < SaveVersion::ExtraWeaponBodies && !weapon.mAdditionalBodies.empty())
                throw std::runtime_error("Articulated loose item physics requires runtime-state version103");
            const auto owner = actorBases.find(reference);
            if (reference.isNull() || owner == actorBases.end() || owner->second != weapon.mBase
                || nativeActors.contains(reference) || reference == mPlayer.mReference)
                throw std::runtime_error("Dangling, actor or mismatched TES4 loose weapon owner");
        }
        checkSize(mNativeGetUpIdles.size(), "native GetUp IDLE list");
        if (mVersion < SaveVersion::GetUpIdles && !mNativeGetUpIdles.empty())
            throw std::runtime_error("Native GetUp IDLE ownership requires schema71");
        for (const auto& [actor, idle] : mNativeGetUpIdles)
        {
            idle.validate();
            const auto values = nativeActors.find(actor);
            const auto life = lives.find(actor);
            if (values == nativeActors.end() || values->second != idle.mBase
                || life == lives.end() || life->second->mBase != idle.mBase
                || runtimeReferenceKey(actor) != actor
                || ESM::FormKey::deserialize(actor.serialize()) != actor)
                throw std::runtime_error("Dangling or mismatched native GetUp IDLE owner");
        }
        checkSize(mNativeGetUpPlayback.size(), "native GetUp playback list");
        if (mVersion < SaveVersion::GetUpPlayback && !mNativeGetUpPlayback.empty())
            throw std::runtime_error("Native GetUp playback requires schema72");
        for (const auto& [actor, playback] : mNativeGetUpPlayback)
        {
            if (mVersion < SaveVersion::GetUpSelections && !playback.mRequestSelections.empty())
                throw std::runtime_error("GetUp request selections require schema73");
            if (mVersion < SaveVersion::PendingGetUpRequests && !playback.mPendingRequests.empty())
                throw std::runtime_error("Pending GetUp requests require schema74");
            if (mVersion < SaveVersion::PhysicalHit && playback.mPhysicalHit)
                throw std::runtime_error("Owned physical hit requires schema75");
            if (!nativeActors.contains(actor) || !lives.contains(actor)
                || runtimeReferenceKey(actor) != actor || ESM::FormKey::deserialize(actor.serialize()) != actor)
                throw std::runtime_error("Dangling native GetUp playback owner");
            const auto clock = mNativeAnimationClocks.find(actor);
            playback.validate(clock == mNativeAnimationClocks.end() ? std::nullopt : std::optional(clock->second));
            if (playback.mPhysicalHit)
            {
                const auto& hit = *playback.mPhysicalHit;
                const auto values = std::find_if(mNativeActorValues.begin(), mNativeActorValues.end(),
                    [&](const auto& value) { return value.mActor == actor; });
                const auto knocked = values->mProcessKnockedState;
                if (values->mProcess == ActorValueProcess::Low || !knocked
                    || (*knocked != ESM4::Knocked::HitDown && *knocked != ESM4::Knocked::HitEntry
                        && *knocked != ESM4::Knocked::Incapacitated && *knocked != ESM4::Knocked::GetUpPending
                        && *knocked != ESM4::Knocked::GetUpPlaying)
                    || (!hit.mApplied && *knocked != ESM4::Knocked::HitEntry)
                    || (hit.mApplied && !mNativeActorRagdolls.contains(actor))
                    || hit.mCauseAction >= mPhysicalActions.mNext || pendingActions.contains(hit.mCauseAction))
                    throw std::runtime_error("Physical hit lost its consumed contact, process or body ownership");
            }
            for (const auto& [id, resource] : playback.mResources)
                if (resource.mBase != nativeActors.at(actor) || resource.mBase != lives.at(actor)->mBase)
                    throw std::runtime_error("GetUp graph resource belongs to another actor base");
            for (const auto& [id, pending] : playback.mPendingRequests)
                if (pending.mBase != nativeActors.at(actor) || pending.mBase != lives.at(actor)->mBase)
                    throw std::runtime_error("Pending GetUp request belongs to another actor base");
        }
        checkSize(mNativeAnimatedReferences.size(), "animated reference body list");
        if (mVersion < SaveVersion::AnimatedReferences && !mNativeAnimatedReferences.empty())
            throw std::runtime_error("Animated reference bodies require runtime-state version85");
        for (const auto& [reference, pose] : mNativeAnimatedReferences)
        {
            pose.validate();
            const auto owner = actorBases.find(reference);
            if (reference.isNull() || owner == actorBases.end() || owner->second != pose.mBase
                || nativeActors.contains(reference) || reference == mPlayer.mReference
                || mNativeLooseWeapons.contains(reference))
                throw std::runtime_error("Dangling, conflicting or mismatched animated reference owner");
        }
        checkSize(mNativeActorRagdolls.size(), "native actor ragdoll list");
        checkSize(mNativeTrapContacts.size(), "native trap contact list");
        if (mVersion < SaveVersion::TrapContacts && !mNativeTrapContacts.empty())
            throw std::runtime_error("Trap contacts require runtime-state version86");
        for (const auto& contact : mNativeTrapContacts)
        {
            const auto graph = mNativeAnimatedReferences.find(contact.mReference);
            const bool phantom = phantomTrapOwners.contains(contact.mReference)
                && contact.mReference != mPlayer.mReference && !nativeActors.contains(contact.mReference);
            if ((graph == mNativeAnimatedReferences.end() && !phantom)
                || contact.mActor.isNull()
                || (contact.mActor != mPlayer.mReference && !nativeActors.contains(contact.mActor)))
                throw std::runtime_error("Dangling trap contact owner or actor");
            // The world admission layer verifies the winning phantom model and body record.
            if (graph == mNativeAnimatedReferences.end()) continue;
            const auto& bodies = graph->second.mBodies;
            const auto body = std::find_if(bodies.begin(), bodies.end(), [&](const auto& candidate) {
                return candidate.mRecord == contact.mBodyRecord;
            });
            if (body == bodies.end() || body->mNativeMotion == RuntimeRagdollMotion::Fixed)
                throw std::runtime_error("Trap contact has no movable body");
        }
        if (mVersion < SaveVersion::ActorRagdolls && !mNativeActorRagdolls.empty())
            throw std::runtime_error("TES4 actor ragdolls require runtime-state version31");
        for (const auto& [actor, pose] : mNativeActorRagdolls)
        {
            pose.validate();
            if (std::any_of(pose.mBodies.begin(), pose.mBodies.end(), [](const auto& body) {
                    return body.mNativeMotion == RuntimeRagdollMotion::Fixed;
                }))
                throw std::runtime_error("Fixed anchors are only supported for animated scenery");
            if (mVersion < SaveVersion::PackedVelocity && pose.mBodies.front().mNativePackedVelocity)
                throw std::runtime_error("TES4 packed ragdoll velocities require runtime-state version32");
            if (mVersion < SaveVersion::RagdollMotion && pose.mBodies.front().mNativeMotion)
                throw std::runtime_error("TES4 logical ragdoll motion requires runtime-state version33");
            if (mVersion < SaveVersion::BlendSnapshots && pose.mNativeBlends)
                throw std::runtime_error("TES4 native blend snapshots require runtime-state version34");
            if (mVersion < SaveVersion::BlendRegistration && pose.mNativeBlends
                && std::any_of(pose.mNativeBlends->begin(), pose.mNativeBlends->end(),
                    [](const auto& blend) { return blend.mRegistration.has_value(); }))
                throw std::runtime_error("TES4 blend registration state requires runtime-state version51");
            if (mVersion < SaveVersion::RagdollControllers && pose.mNativeControllers)
                throw std::runtime_error("TES4 ragdoll controllers require runtime-state version35");
            if (mVersion < SaveVersion::InternalFilters && pose.mInternalFilters)
                throw std::runtime_error("TES4 internal filters require runtime-state version52");
            if (mVersion < SaveVersion::WorldRegistration && pose.mWorldRegistration)
                throw std::runtime_error("TES4 World registrations require runtime-state version50");
            const auto values = nativeActors.find(actor);
            if (values == nativeActors.end() || !lives.contains(actor) || values->second != pose.mBase)
                throw std::runtime_error("Dangling or mismatched TES4 ragdoll owner");
        }
        if (mVersion < SaveVersion::ActorKnockback && !mNativeActorKnockback.empty())
            throw std::runtime_error("TES4 actor knockback requires runtime-state version30");
        for (const auto& [actor, pulse] : mNativeActorKnockback)
        {
            if (!nativeActors.contains(actor) || !lives.contains(actor)
                || !std::isfinite(pulse.mRemaining) || pulse.mRemaining < 0)
                throw std::runtime_error("Invalid or dangling TES4 native actor knockback");
            for (float component : pulse.mAcceleration)
                if (!std::isfinite(component))
                    throw std::runtime_error("Nonfinite TES4 native actor knockback");
        }
        for (const auto& [actor, clock] : mNativeAnimationClocks)
            if (!nativeActors.contains(actor) || !lives.contains(actor) || !std::isfinite(clock) || clock < 0)
                throw std::runtime_error("Invalid or dangling TES4 native animation clock");
        std::map<ESM::FormKey, const RuntimeActorValues*> reactionValues;
        if (std::any_of(mNativeMeleeStates.begin(), mNativeMeleeStates.end(),
                [](const auto& entry) { return entry.second.mDodge || entry.second.mReaction || entry.second.mFirstPerson
                    || entry.second.mPassiveSequence || !entry.second.mRetiringSequences.empty()
                    || !entry.second.mHeldBlocks.empty()
                    || (entry.second.mStrike && entry.second.mStrike->mKind == MeleeStrikeKind::Counter); }))
            for (const auto& values : mNativeActorValues) reactionValues.emplace(values.mActor, &values);
        std::set<std::uint64_t> meleeIds;
        for (const auto& [actor, melee] : mNativeMeleeStates)
        {
            melee.validate();
            if (melee.mDodge)
            {
                const auto values = reactionValues.find(actor);
                const auto& dodge = *melee.mDodge;
                if (mVersion < SaveVersion::Dodge || !meleeIds.insert(dodge.mActionId).second
                    || !mNativeAnimationClocks.contains(actor) || dodge.mActionId >= mPhysicalActions.mNext
                    || pendingActions.contains(dodge.mActionId) || values == reactionValues.end()
                    || values->second->mOwner != ActorValueOwner::Player
                    || values->second->mProcess != ActorValueProcess::Active
                    || values->second->mProcessKnockedState != ESM4::Knocked::Upright
                    || values->second->mProcessAction != ESM4::ProcessAction::BlockingDodge)
                    throw std::runtime_error("Lost TES4 blocking dodge process/action ownership");
            }
            if (mVersion < SaveVersion::MeleeReleaseLatch && melee.mInput.mRequireRelease)
                throw std::runtime_error("Release-required TES4 melee input requires schema76");
            const auto life = lives.find(actor);
            if (!nativeActors.contains(actor) || life == lives.end() || life->second->mPhase != ActorLifePhase::Alive)
                throw std::runtime_error("Dangling or incapacitated TES4 melee state owner");
            const auto validateCounter = [&](const RuntimeMeleeStrike& strike, bool primary, float counterClock) {
                if (strike.mKind != MeleeStrikeKind::Counter) return;
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::CounterAttacks || (primary && (values == reactionValues.end()
                        || values->second->mProcess != ActorValueProcess::Active
                        || values->second->mProcessAction != strike.processAction())))
                    throw std::runtime_error("Unsupported or mismatched TES4 counter action");
                if (strike.mInactive && strike.mRetirement && (!strike.mRetirement->mStartClock
                        || counterClock < static_cast<float>(double(*strike.mRetirement->mStartClock)
                            + strike.mRetirement->mDuration)))
                    throw std::runtime_error("Premature TES4 counter deactivation");
            };
            if (melee.mStrike) validateCounter(*melee.mStrike, true,
                mNativeAnimationClocks.contains(actor) ? mNativeAnimationClocks.at(actor) : 0.f);
            if (melee.mFirstPerson && melee.mFirstPerson->mStrike)
                validateCounter(*melee.mFirstPerson->mStrike, false, melee.mFirstPerson->mClock);
            const auto validatePassive = [&](const std::optional<RuntimePassiveMeleeSequence>& passive, float clock) {
                if (!passive) return;
                if (const auto* strike = std::get_if<RuntimeMeleeStrike>(&passive->mSequence))
                    validateCounter(*strike, false, clock);
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::PassiveSequences || !mNativeAnimationClocks.contains(actor)
                    || passive->cause() >= mPhysicalActions.mNext || pendingActions.contains(passive->cause())
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned, replaying or unsupported TES4 passive sequence");
                if (const auto* reaction = std::get_if<RuntimeMeleeReaction>(&passive->mSequence);
                    reaction && reaction->mInactive && reaction->mRetirement
                    && clock < static_cast<float>(double(*reaction->mRetirement->mStartClock)
                        + reaction->mRetirement->mDuration))
                    throw std::runtime_error("Premature TES4 passive reaction deactivation");
            };
            const auto clock = mNativeAnimationClocks.find(actor);
            validatePassive(melee.mPassiveSequence, clock == mNativeAnimationClocks.end() ? 0.f : clock->second);
            if (melee.mFirstPerson)
                validatePassive(melee.mFirstPerson->mPassiveSequence, melee.mFirstPerson->mClock);
            const auto validateHeld = [&](const auto& sequences, float viewClock) {
                if (sequences.empty()) return;
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::HeldBlocks || clock == mNativeAnimationClocks.end()
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or unsupported TES4 held-block cache");
                for (const auto& sequence : sequences)
                    if (sequence.mRetirement && sequence.mRetirement->mStartClock)
                    {
                        const float start = *sequence.mRetirement->mStartClock;
                        if (start > viewClock || (sequence.mInactive && viewClock
                                < start + sequence.mRetirement->mDuration))
                            throw std::runtime_error("Invalid TES4 held-block retirement clock");
                    }
            };
            validateHeld(melee.mHeldBlocks, clock == mNativeAnimationClocks.end() ? 0.f : clock->second);
            if (melee.mFirstPerson) validateHeld(melee.mFirstPerson->mHeldBlocks, melee.mFirstPerson->mClock);
            if (melee.mAiIntent)
            {
                const auto& target = melee.mAiIntent->mTarget;
                const auto targetLife = lives.find(target);
                const auto pair = actor < target ? std::make_pair(actor, target) : std::make_pair(target, actor);
                if (mVersion < SaveVersion::MeleeIntent || actor == mPlayer.mReference || target == actor
                    || !nativeActors.contains(target) || targetLife == lives.end()
                    || targetLife->second->mPhase != ActorLifePhase::Alive
                    || !mNativeCombatEngagements.contains(pair))
                    throw std::runtime_error("Invalid, dangling or unsupported TES4 melee AI intent");
            }
            if (melee.mReaction)
            {
                const auto& reaction = *melee.mReaction;
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::MeleeReactions || (mVersion < SaveVersion::ReactionPose && reaction.mPoseSnapshot)
                    || !mNativeAnimationClocks.contains(actor)
                    || reaction.mContactId >= mPhysicalActions.mNext || pendingActions.contains(reaction.mContactId)
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active
                    || values->second->mProcessAction != reaction.processAction())
                    throw std::runtime_error("Unowned, replaying or mismatched TES4 melee reaction");
                if (reaction.mInactive && (mVersion < SaveVersion::SequenceRetirement
                        || (reaction.mRetirement && mNativeAnimationClocks.at(actor)
                            < static_cast<float>(double(*reaction.mRetirement->mStartClock)
                                + reaction.mRetirement->mDuration))))
                    throw std::runtime_error("Premature or unsupported TES4 melee reaction deactivation");
            }
            if (melee.mFirstPerson)
            {
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::FirstPersonMelee || actor != mPlayer.mReference || !mNativeAnimationClocks.contains(actor)
                    || values == reactionValues.end() || values->second->mOwner != ActorValueOwner::Player
                    || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or unsupported TES4 first-person melee state");
                if (const auto& reaction = melee.mFirstPerson->mReaction;
                    reaction && (reaction->mContactId >= mPhysicalActions.mNext
                        || pendingActions.contains(reaction->mContactId)))
                    throw std::runtime_error("Unowned or replaying TES4 first-person melee reaction");
                if (const auto& strike = melee.mFirstPerson->mStrike; strike)
                {
                    if (mVersion < SaveVersion::StrikePoses || strike->mActionId >= mPhysicalActions.mNext
                        || (!melee.mStrike && (!strike->mContactCommitted
                            || pendingActions.contains(strike->mActionId))))
                        throw std::runtime_error("Unowned or replaying TES4 first-person melee strike");
                }
                for (const auto& sequence : melee.mFirstPerson->mRetiringSequences)
                    if (mVersion < SaveVersion::StrikePoses || sequence.mContactId >= mPhysicalActions.mNext
                        || pendingActions.contains(sequence.mContactId))
                        throw std::runtime_error("Unowned or replaying TES4 first-person retiring sequence");
            }
            for (const auto& sequence : melee.mRetiringSequences)
            {
                const auto values = reactionValues.find(actor);
                if (mVersion < SaveVersion::SequenceRetirement || !mNativeAnimationClocks.contains(actor)
                    || sequence.mContactId >= mPhysicalActions.mNext || pendingActions.contains(sequence.mContactId)
                    || values == reactionValues.end() || values->second->mProcess != ActorValueProcess::Active)
                    throw std::runtime_error("Unowned or replaying TES4 retiring melee sequence");
            }
            if (melee.mStrike)
            {
                const auto& strike = *melee.mStrike;
                if (mVersion < SaveVersion::StrikePoses && strike.mPoseSnapshot)
                    throw std::runtime_error("TES4 captured strike pose requires version58");
                if (mVersion < SaveVersion::OrdinaryMeleePhase && strike.mOrdinaryPhase != OrdinaryMeleePhase::Start)
                    throw std::runtime_error("TES4 ordinary melee phase requires runtime-state version 22");
                if (mVersion < SaveVersion::PowerAttackPhase && strike.mPowerPhase)
                    throw std::runtime_error("TES4 power melee phase requires runtime-state version49");
                if (strike.mSequenceTiming && (mVersion < SaveVersion::AnimationClocks || !mNativeAnimationClocks.contains(actor)))
                    throw std::runtime_error("TES4 sequence timing requires version23 and an actor clock");
                const auto owner = mPhysicalActionOwners.find(strike.mActionId);
                const bool pending = pendingActions.contains(strike.mActionId);
                if (!meleeIds.insert(strike.mActionId).second || strike.mActionId >= mPhysicalActions.mNext
                    || (strike.mContactCommitted ? pending
                        : !pending || owner == mPhysicalActionOwners.end() || owner->second != actor))
                    throw std::runtime_error("Invalid, duplicate or replaying TES4 melee action identity");
            }
        }
        checkSize(mNativeMagicProjectiles.size(), "native magic projectile list");
        checkSize(mNativeArrowProjectiles.size(), "native arrow projectile list");
        if (!mNextArrowProjectile || (mVersion < SaveVersion::ArrowProjectiles && (!mNativeArrowProjectiles.empty() || mNextArrowProjectile != 1)))
            throw std::runtime_error("Native arrow flight requires runtime-state version96");
        for (const auto& [id, projectile] : mNativeArrowProjectiles)
        {
            projectile.validate();
            if (projectile.mEnchanted && mVersion < SaveVersion::EnchantedArrows)
                throw std::runtime_error("Charged arrow flight requires runtime-state version 115");
            if (projectile.mBow.isDynamic() && (mVersion < SaveVersion::TimedMagic || projectile.mCaster != mPlayer.mReference))
                throw std::invalid_argument("An enchanted player-made bow requires its Player owner and runtime version 134");
            if (projectile.mPoison.isDynamic() && mVersion < SaveVersion::TimedMagic)
                throw std::invalid_argument("Crafted arrow poison requires a newer runtime version");
            if (!projectile.mPoison.isNull() && mVersion < SaveVersion::PoisonedArrows)
                throw std::runtime_error("Poisoned arrow flight requires runtime-state version 125");
            if (!projectile.mPoison.isNull() && projectile.mCaster != mPlayer.mReference)
                throw std::runtime_error("Poisoned arrow flight requires its Player owner");
            if (!id || id >= mNextArrowProjectile || !nativeActors.contains(projectile.mCaster))
                throw std::runtime_error("Dangling native arrow caster or serial");
        }
        if (!mNextMagicProjectile || (mVersion < SaveVersion::MagicProjectiles && (!mNativeMagicProjectiles.empty() || mNextMagicProjectile != 1)))
            throw std::runtime_error("Invalid native magic projectile serial or state version");
        for (const auto& [id, projectile] : mNativeMagicProjectiles)
        {
            projectile.validate();
            if (projectile.mEffectCode == ESM::fourCC("STRP") && mVersion < SaveVersion::CapturedSouls)
                throw std::runtime_error("Soul Trap staff projectiles require native save v135");
            if ((projectile.mEffectCode == SpellProjectile && mVersion < SaveVersion::TimedMagic)
                || (projectile.mSource.isDynamic() && !mPlayerSpellOverrides.contains(projectile.mSource)))
                throw std::runtime_error("Unknown player spell projectile source");
            if (!projectile.mTarget.isNull() && (mVersion < SaveVersion::ProjectileTargets || !nativeActors.contains(projectile.mTarget)
                    || nativeActors.contains(projectile.mCaster)))
                throw std::runtime_error("Invalid native marker projectile recipient");
            if (mVersion < SaveVersion::SpellChameleon && (projectile.mEffectCode == ESM::fourCC("CHML")
                || projectile.mEffectCode == ESM::fourCC("DSPL")))
                throw std::runtime_error("Scripted utility projectiles require TES4 runtime v119");
            const bool placedDamageSource = (projectile.mEffectCode == ESM::fourCC("FIDG")
                    || projectile.mEffectCode == ESM::fourCC("FRDG") || projectile.mEffectCode == ESM::fourCC("SHDG")
                    || projectile.mEffectCode == ESM::fourCC("DGHE")
                    || (mVersion >= SaveVersion::ProjectileTargets && projectile.mEffectCode == ESM::fourCC("REHE")))
                && projectile.mCaster.isContent() && actorBases.contains(projectile.mCaster);
            if (!id || id >= mNextMagicProjectile || (!nativeActors.contains(projectile.mCaster) && !placedDamageSource))
                throw std::runtime_error("Dangling native magic projectile caster or serial");
        }
        checkSize(mNativeSpellCasts.size(), "native spell cast list");
        if (mVersion < SaveVersion::SpellCasts && !mNativeSpellCasts.empty())
            throw std::runtime_error("Native spell casts require runtime-state version87");
        for (const auto& [actor, cast] : mNativeSpellCasts)
        {
            cast.validate();
            if (cast.mSpell.isDynamic() && (actor != mPlayer.mReference || !mPlayerSpellOverrides.contains(cast.mSpell)))
                throw std::runtime_error("Unowned custom spell cast");
            const auto life = lives.find(actor);
            const auto melee = mNativeMeleeStates.find(actor);
            if (!nativeActors.contains(actor) || life == lives.end() || life->second->mPhase != ActorLifePhase::Alive
                || mNativeBowStates.contains(actor)
                || (melee != mNativeMeleeStates.end() && (melee->second.mStrike || melee->second.mReaction
                    || melee->second.mDodge || melee->second.mPassiveSequence
                    || (melee->second.mFirstPerson && (melee->second.mFirstPerson->mStrike
                        || melee->second.mFirstPerson->mReaction || melee->second.mFirstPerson->mPassiveSequence)))))
                throw std::runtime_error("Dangling, dead or conflicting native spell caster");
        }
        if (mVersion < SaveVersion::BowPlayback && !mNativeBowStates.empty())
            throw std::runtime_error("TES4 owned bow playback requires runtime-state version38");
        for (const auto& [actor, bow] : mNativeBowStates)
        {
            bow.validate();
            if (bow.mPlayerHoldLatched && (mVersion < SaveVersion::BowHoldLatch || actor != mPlayer.mReference))
                throw std::runtime_error("Native Player bow hold latch requires Player ownership and version39");
            const auto life = lives.find(actor);
            const auto melee = mNativeMeleeStates.find(actor);
            const auto owner = mPhysicalActionOwners.find(bow.mActionId);
            const bool pending = pendingActions.contains(bow.mActionId);
            if (!nativeActors.contains(actor) || life == lives.end()
                || life->second->mPhase != ActorLifePhase::Alive || !mNativeAnimationClocks.contains(actor)
                || (melee != mNativeMeleeStates.end() && (melee->second.mStrike || melee->second.mReaction
                    || melee->second.mPassiveSequence
                    || (melee->second.mFirstPerson && (melee->second.mFirstPerson->mReaction
                        || melee->second.mFirstPerson->mStrike || melee->second.mFirstPerson->mPassiveSequence))))
                || !meleeIds.insert(bow.mActionId).second || bow.mActionId >= mPhysicalActions.mNext
                || (bow.mReleaseCommitted ? pending
                    : !pending || owner == mPhysicalActionOwners.end() || owner->second != actor))
                throw std::runtime_error("Dangling, duplicate or replaying TES4 bow ownership");
        }
        if (mVersion < SaveVersion::PackageEvents && !mPendingPackageDone.empty())
            throw std::runtime_error("TES4 runtime-state versions before 6 cannot contain pending package events");
        for (const RuntimePackageDoneEvent& event : mPendingPackageDone)
            if (event.mActor.isNull() || event.mPackage.isNull() || event.mKind > PackageEventKind::Start
                || (mVersion < SaveVersion::PackageEventKind && event.mKind != PackageEventKind::Done))
                throw std::runtime_error("Invalid TES4 pending package completion identity");
        if (mVersion < SaveVersion::ScriptInstances && (mScriptEventSequence != 0 || !mScriptInstances.empty() || !mQuests.empty()))
            throw std::runtime_error("TES4 runtime-state version 1 cannot contain ObScript state");
        if (mVersion < SaveVersion::ActorAI && !mDetectionVectors.empty())
            throw std::runtime_error("TES4 runtime-state version 1/2/3/4 cannot contain detection vectors");
        if (mVersion < SaveVersion::PlayerMetadata && (!mPlayer.mName.empty() || !mPlayer.mRace.isNull() || !mPlayer.mClass.isNull()
                || !mPlayer.mBirthSign.isNull() || mPlayer.mFemale || mPlayer.mCharacterGenerationFlags != 0))
            throw std::runtime_error("TES4 runtime-state version 1/2 cannot contain character-generation state");
        if (mVersion >= SaveVersion::PlayerMetadata
            && (mPlayer.mName.size() > maxPlayerNameBytes || mPlayer.mRace.isNull() || mPlayer.mClass.isNull()))
            throw std::runtime_error("Invalid TES4 runtime-state character-generation state");
        if (mPlayer.mAwardedSkillBooks.size() > sMaximumCollectionSize
            || (mVersion < SaveVersion::SkillBookHistory && !mPlayer.mAwardedSkillBooks.empty()))
            throw std::runtime_error("Invalid TES4 awarded skill-book history/version");
        for (const auto& book : mPlayer.mAwardedSkillBooks)
            if (!book.isContent() || ESM::FormKey::deserialize(book.serialize()) != book)
                throw std::runtime_error("Invalid TES4 awarded skill-book base");
        if (mPlayer.mCharacterGeneration)
        {
            if (mVersion < SaveVersion::CharacterGenerationHistory)
                throw std::runtime_error("native chargen history requires version80");
            mPlayer.mCharacterGeneration->validate();
        }
        if (mPlayer.mAppearance)
        {
            if (mVersion < SaveVersion::PlayerAppearance)
                throw std::runtime_error("TES4 player appearance requires version 133");
            mPlayer.mAppearance->validate();
        }
        if (mVersion >= SaveVersion::PlayerMetadata && mPlayer.mCharacterGenerationFlags > 0x1f)
            throw std::runtime_error("Invalid TES4 runtime-state character-generation flags");

        if (mPlayer.mReference.isNull() || mPlayer.mCell.isNull())
            throw std::runtime_error("TES4 runtime-state player has a null required FormKey");

        std::set<std::string> plugins;
        for (const RuntimeContentIdentity& content : mContent)
        {
            const std::string plugin = ESM::normalizePluginName(content.mPlugin);
            if (!plugins.insert(plugin).second)
                throw std::runtime_error("Duplicate TES4 runtime-state content identity: " + plugin);
            if (content.mFingerprint.empty())
                throw std::runtime_error("TES4 runtime-state content fingerprint is empty");
        }

        validatePosition(mPlayer.mPosition);
        for (const auto& [name, value] : mPlayer.mActorValues)
        {
            if (name.empty() || !std::isfinite(value))
                throw std::runtime_error("Invalid TES4 runtime-state player actor value");
        }
        std::set<ESM::FormKey> inventoryScriptOwners;
        const auto validateInventory = [&](const std::vector<RuntimeInventoryItem>& inventory,
                                           std::string_view label, bool actorInventory) {
            std::uint32_t occupiedSlots = 0;
            std::uint8_t occupiedHotkeys = 0;
            for (const RuntimeInventoryItem& item : inventory)
            {
                validateOwnershipExtras(item.mOwnershipRank, item.mOwnershipGlobal, mVersion);
                if (item.mSoulLevel && (mVersion < SaveVersion::CapturedSouls || item.mSoulLevel > 5
                    || !item.mWeaponPoison.isNull() || item.mBoundSource))
                    throw std::runtime_error("Invalid captured soul level");
                if (item.mNegativeCount && (mVersion < SaveVersion::NegativeInventoryCounts || item.mCount <= 0))
                    throw std::runtime_error("Invalid signed native inventory stack");
                if (!item.mWeaponPoison.isNull() && (mVersion < SaveVersion::WeaponPoison || !weaponPoisonIdentity(item.mWeaponPoison)
                    || (mVersion < SaveVersion::TimedWeaponPoison && item.mWeaponPoison.isDynamic())
                    || ESM::FormKey::deserialize(item.mWeaponPoison.serialize()) != item.mWeaponPoison
                    || item.mCount != 1 || item.mBoundSource))
                    throw std::runtime_error("Invalid native weapon coating");
                if (!item.mScriptOwner.isNull())
                {
                    const auto& key = item.mScriptOwner;
                    if (mVersion < SaveVersion::InventoryScripts || !key.isDynamic() || key.mNamespace != "inventory-script"
                        || !key.mValue || key.mValue >= mNextDynamicSerial || item.mCount != 1
                        || ESM::FormKey::deserialize(key.serialize()) != key
                        || !inventoryScriptOwners.insert(key).second)
                        throw std::runtime_error("Invalid or duplicate inventory script identity");
                }
                if (item.mBoundSource && (mVersion < SaveVersion::BoundEquipment || !item.mBoundSource->mSpell.isContent()
                    || ESM::FormKey::deserialize(item.mBoundSource->mSpell.serialize()) != item.mBoundSource->mSpell
                    || item.mCount != 1 || item.mHotkey != Oblivion::UnassignedHotkey))
                    throw std::runtime_error("Invalid or unsupported native bound item source");
                if (item.mExtraScale && (mVersion < SaveVersion::InventoryScale || !std::isfinite(*item.mExtraScale)))
                    throw std::runtime_error("Invalid or unsupported native inventory scale");
                if (item.mBase.isNull() || item.mCount == 0 || (mVersion >= SaveVersion::InventoryExtras && item.mCount < 0))
                    throw std::runtime_error("Invalid TES4 runtime-state " + std::string(label) + " entry");
                if (mVersion < SaveVersion::InventoryExtras)
                {
                    if (item.mCondition != Oblivion::NoItemCondition || item.mCharge != Oblivion::NoItemCharge || item.mEquippedSlots != 0
                        || item.mHotkey != Oblivion::UnassignedHotkey || !item.mOwner.isNull() || item.mRemainingUsageTime != Oblivion::NoUsageTime)
                        throw std::runtime_error("TES4 runtime-state version 1/2/3 cannot contain M13 item state");
                    continue;
                }
                if (!std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != Oblivion::NoItemCondition)
                    || item.mCondition > std::numeric_limits<float>::max()
                    || !std::isfinite(item.mCharge) || item.mCharge < Oblivion::NoItemCharge
                    || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < Oblivion::NoUsageTime
                    || (item.mEquippedSlots & ~InventorySlotMask) != 0 || !Oblivion::validHotkey(item.mHotkey))
                    throw std::runtime_error("Invalid TES4 runtime-state " + std::string(label) + " metadata");
                if (mVersion < SaveVersion::FloatItemCondition && (double(item.mCondition) > std::numeric_limits<std::int32_t>::max()
                    || std::trunc(item.mCondition) != item.mCondition
                    || (item.mCondition == 0 && std::signbit(item.mCondition))))
                    throw std::runtime_error("Fractional TES4 condition requires runtime-state version24");
                if (!actorInventory && item.mHotkey != Oblivion::UnassignedHotkey)
                    throw std::runtime_error("TES4 reference inventory cannot contain player hotkeys");
                if ((occupiedSlots & item.mEquippedSlots) != 0)
                    throw std::runtime_error("Conflicting TES4 runtime-state equipped slots");
                occupiedSlots |= item.mEquippedSlots;
                if (item.mHotkey >= 0)
                {
                    const std::uint8_t bit = static_cast<std::uint8_t>(1u << item.mHotkey);
                    if ((occupiedHotkeys & bit) != 0)
                        throw std::runtime_error("Duplicate TES4 runtime-state inventory hotkey");
                    occupiedHotkeys |= bit;
                }
            }
        };
        validateInventory(mPlayer.mInventory, "player inventory", true);
        checkSize(mNativeBoundAbilities.size(), "bound ability owner map");
        if (mVersion < SaveVersion::BoundEquipment && !mNativeBoundAbilities.empty())
            throw std::runtime_error("Bound abilities require runtime-state version83");
        for (const auto& [actor, abilities] : mNativeBoundAbilities)
        {
            if (actor.isNull() || abilities.empty()) throw std::runtime_error("Invalid bound ability owner");
            checkSize(abilities.size(), "bound ability list");
            std::set<ESM::FormKey> spells;
            for (const auto& ability : abilities)
            {
                if (!ability.mSpell.isContent()
                    || ESM::FormKey::deserialize(ability.mSpell.serialize()) != ability.mSpell
                    || !spells.insert(ability.mSpell).second)
                    throw std::runtime_error("Invalid or duplicate bound ability spell");
                validateInventory(ability.mDisplacedEquipment, "displaced bound equipment", false);
                if (!std::isfinite(ability.mRemainingSeconds) || ability.mRemainingSeconds < 0
                    || (ability.mRemainingSeconds > 0 && (mVersion < SaveVersion::BoundAbilityDuration || actor != mPlayer.mReference)))
                    throw std::runtime_error("Invalid bound spell timer");
                for (const auto& item : ability.mDisplacedEquipment)
                    if (item.mBoundSource || item.mCount != 1 || !item.mEquippedSlots)
                        throw std::runtime_error("Invalid displaced bound equipment instance");
            }
        }
        const auto validateBoundInstances = [&](const ESM::FormKey& actor,
                                                const std::vector<RuntimeInventoryItem>& inventory) {
            std::set<BoundItemSource> sources;
            const auto owner = mNativeBoundAbilities.find(actor);
            for (const auto& item : inventory)
                if (item.mBoundSource)
                {
                    if (owner == mNativeBoundAbilities.end() || !sources.insert(*item.mBoundSource).second
                        || std::none_of(owner->second.begin(), owner->second.end(), [&](const auto& ability) {
                            return ability.mSpell == item.mBoundSource->mSpell;
                        })) throw std::runtime_error("Orphan or duplicate bound item instance for "
                            + actor.serialize() + " from " + item.mBoundSource->mSpell.serialize());
                }
            if (owner != mNativeBoundAbilities.end())
                for (const auto& ability : owner->second)
                    if (std::none_of(sources.begin(), sources.end(), [&](const auto& source) {
                        return source.mSpell == ability.mSpell;
                    })) throw std::runtime_error("Bound ability has no owned inventory instance for "
                        + actor.serialize() + " from " + ability.mSpell.serialize());
        };
        validateBoundInstances(mPlayer.mReference, mPlayer.mInventory);
        for (const auto& reference : mReferences)
        {
            if (reference.mKey != mPlayer.mReference)
                validateBoundInstances(reference.mKey, reference.mInventory);
            // The auxiliary player reference holds world metadata such as drop relations.
            else if (std::ranges::any_of(reference.mInventory, [](const auto& item) { return item.mBoundSource.has_value(); }))
                throw std::runtime_error("Bound player items must be in the player inventory");
        }
        for (const auto& [actor, abilities] : mNativeBoundAbilities)
            if (actor != mPlayer.mReference && std::none_of(mReferences.begin(), mReferences.end(),
                [&](const auto& ref) { return ref.mKey == actor; }))
                throw std::runtime_error("Bound ability has no saved actor reference");

        for (const auto& [key, value] : mGlobals)
        {
            if (key.isNull())
                throw std::runtime_error("TES4 runtime-state global has a null FormKey");
            validateValue(value);
        }

        std::set<ESM::FormKey> referenceKeys;
        for (const RuntimeReferenceState& reference : mReferences)
        {
            validateOwnershipExtras(reference.mOwnershipRank, reference.mOwnershipGlobal, mVersion);
            reference.mDropRelations.validate();
            if (mVersion < SaveVersion::DropRelations && !reference.mDropRelations.empty())
                throw std::runtime_error("Native drop relations require runtime-state version47");
            if (reference.mKey.isNull() || reference.mBase.isNull() || reference.mCell.isNull())
                throw std::runtime_error("TES4 runtime-state reference has a null required FormKey");
            if (!referenceKeys.insert(reference.mKey).second)
                throw std::runtime_error("Duplicate TES4 runtime-state reference: " + reference.mKey.serialize());
            if (reference.mOwner && reference.mOwner->isNull())
                throw std::runtime_error("TES4 runtime-state reference has a null owner");
            if (!reference.mWeaponPoison.isNull() && (mVersion < SaveVersion::WeaponPoison || !weaponPoisonIdentity(reference.mWeaponPoison)
                || (mVersion < SaveVersion::TimedWeaponPoison && reference.mWeaponPoison.isDynamic())
                || ESM::FormKey::deserialize(reference.mWeaponPoison.serialize()) != reference.mWeaponPoison))
                throw std::runtime_error("Invalid loose weapon coating");
            for (const auto extra : {reference.mItemCondition, reference.mItemCharge})
                if (extra && (mVersion < SaveVersion::PlacedItemState || !std::isfinite(*extra) || *extra < 0))
                    throw std::runtime_error("Invalid TES4 loose item extra or runtime-state version");
            if (reference.mSoulLevel && (mVersion < SaveVersion::CapturedSouls || reference.mSoulLevel > 5
                || !reference.mWeaponPoison.isNull()))
                throw std::runtime_error("Invalid loose captured soul level");
            if ((reference.mItemCondition || reference.mItemCharge || !reference.mWeaponPoison.isNull()
                    || reference.mSoulLevel)
                && (reference.mActorDrawState || nativeActors.contains(reference.mKey)
                    || lives.contains(reference.mKey) || reference.mKey == mPlayer.mReference))
                throw std::runtime_error("TES4 actor reference cannot own loose item extras");
            validatePosition(reference.mPosition);
            checkSize(reference.mInventory.size(), "reference inventory");
            checkSize(reference.mCustomState.size(), "reference custom state");
            validateInventory(reference.mInventory, "reference inventory", false);
            for (const auto& [name, value] : reference.mCustomState)
            {
                if (name.empty())
                    throw std::runtime_error("TES4 runtime-state custom-state key is empty");
                validateValue(value);
                if (name == "obscript.look_target" || name == "obscript.last_activator")
                {
                    const auto* saved = std::get_if<std::string>(&value);
                    try
                    {
                        if (saved == nullptr || *saved == "null"
                            || ESM::FormKey::deserialize(*saved).serialize() != *saved)
                            throw std::invalid_argument("expected a canonical non-null FormKey");
                    }
                    catch (const std::invalid_argument&)
                    {
                        throw std::runtime_error("Invalid TES4 scripted reference in " + name);
                    }
                }
            }
        }

        std::set<std::pair<std::string, ESM::FormKey>> scriptKeys;
        for (const RuntimeScriptInstance& script : mScriptInstances)
        {
            if (script.mContext.isDynamic() && script.mContext.mNamespace == "inventory-script"
                && !inventoryScriptOwners.contains(script.mContext))
                throw std::runtime_error("Dangling inventory script instance");
            if (script.mUnit.empty() || script.mContext.isNull())
                throw std::runtime_error("TES4 runtime-state script instance has a null identity");
            if (!scriptKeys.emplace(script.mUnit, script.mContext).second)
                throw std::runtime_error("Duplicate TES4 runtime-state script instance: " + script.mUnit);
            checkSize(script.mLocals.size(), "script local list");
            for (const RuntimeScriptValue& value : script.mLocals)
                validateScriptValue(value);
            if (const auto& effect = script.mTimedEffect;
                effect && (mVersion < SaveVersion::TimedScriptEffects
                    || (script.mContext != mPlayer.mReference && !referenceKeys.contains(script.mContext))
                    || !effect->mSource.isContent()
                    || (!effect->mCaster.isNull() && (mVersion < SaveVersion::TimedEffectCaster || (effect->mCaster != mPlayer.mReference
                        && !referenceKeys.contains(effect->mCaster))))
                    || !std::isfinite(effect->mRemainingSeconds) || effect->mRemainingSeconds < 0))
                throw std::runtime_error("Invalid timed TES4 script effect");
        }

        std::set<ESM::FormKey> questKeys;
        for (const RuntimeQuestState& quest : mQuests)
        {
            if (quest.mQuest.isNull() || !questKeys.insert(quest.mQuest).second)
                throw std::runtime_error("Invalid or duplicate TES4 runtime-state quest");
            if (mVersion < SaveVersion::QuestCompletion && quest.mCompleted)
                throw std::runtime_error("TES4 runtime-state quest completion requires version 122");
            checkSize(quest.mCompletedStages.size(), "completed quest stage list");
            if (!std::is_sorted(quest.mCompletedStages.begin(), quest.mCompletedStages.end())
                || std::adjacent_find(quest.mCompletedStages.begin(), quest.mCompletedStages.end())
                    != quest.mCompletedStages.end())
                throw std::runtime_error("TES4 runtime-state completed quest stages are not sorted and unique");
            checkSize(quest.mJournal.size(), "quest journal");
            if (mVersion < SaveVersion::QuestJournal && !quest.mJournal.empty())
                throw std::runtime_error("TES4 runtime-state quest journal requires version 107");
            for (const auto& update : quest.mJournal)
            {
                checkSize(update.mEntries.size(), "quest journal entries");
                if (!std::ranges::binary_search(quest.mCompletedStages, update.mStage)
                    || !std::ranges::is_sorted(update.mEntries)
                    || std::ranges::adjacent_find(update.mEntries) != update.mEntries.end())
                    throw std::runtime_error("Invalid TES4 runtime-state quest journal update");
            }
        }

        if (mVersion >= SaveVersion::ActorAI)
        {
            if (mAiRngState == 0)
                throw std::runtime_error("TES4 runtime-state AI RNG state must be non-zero");

            std::set<ESM::FormKey> actorKeys;
            std::map<ESM::FormKey, const RuntimeActorAiState*> actorAiByKey;
            for (const RuntimeActorAiState& actor : mActorAi)
            {
                if (actor.mActor.isNull() || actor.mBase.isNull() || actor.mCell.isNull()
                    || !actorKeys.insert(actor.mActor).second)
                    throw std::runtime_error("Invalid or duplicate TES4 runtime-state actor AI identity");
                actorAiByKey.emplace(actor.mActor, &actor);
                if (!actor.mCompanionSideWith.isNull() && actor.mCompanionSideWith == actor.mActor)
                    throw std::runtime_error("TES4 actor companion side-with points to itself");
                if (actor.mSource == PackageSource::None)
                {
                    if (!actor.mPackage.isNull() || actor.mPackageType != AIPackageType::Unknown
                        || actor.mProcedure != PackageProcedure::None)
                        throw std::runtime_error("TES4 idle actor AI state contains a package");
                }
                else if (actor.mPackage.isNull() || actor.mPackageType == AIPackageType::Unknown
                    || actor.mProcedure != packageProcedure(actor.mPackageType))
                    throw std::runtime_error("TES4 active actor AI state has an invalid package identity");
                if (actor.mSource == PackageSource::Script && actor.mScriptPackage.isNull())
                    throw std::runtime_error("TES4 script-owned actor AI state has no script package");
                if (actor.mPathgrid.isNull() && actor.mPathNode != 0)
                    throw std::runtime_error("TES4 actor AI state has a node without a pathgrid");
                if (actor.mFormationIndex < -1 || actor.mRepathAttempts > ESM4::MaxRepathAttempts
                    || actor.mInterruptionReason.size() > maxInterruptionReasonBytes)
                    throw std::runtime_error("Invalid TES4 actor AI counters: " + actor.mActor.serialize()
                        + " repath=" + std::to_string(actor.mRepathAttempts)
                        + " formation=" + std::to_string(actor.mFormationIndex)
                        + " interruption_size=" + std::to_string(actor.mInterruptionReason.size()));
                if (actor.mDoorAnimationStarted
                    && (mVersion < SaveVersion::DoorAnimation || actor.mPhase != PackagePhase::Door || actor.mDoor.isNull()))
                    throw std::runtime_error(
                        "Invalid TES4 actor AI door-animation state: " + actor.mActor.serialize());
                const auto validTimer = [&](float value, std::string_view name) {
                    if (!std::isfinite(value) || value < 0.f)
                        throw std::runtime_error("Invalid TES4 actor AI " + std::string(name) + ": "
                            + std::to_string(value) + " for " + actor.mActor.serialize());
                };
                validTimer(actor.mActionTimer, "action timer");
                validTimer(actor.mDurationRemaining, "duration");
                validTimer(actor.mNoProgressSeconds, "no-progress timer");
                validTimer(actor.mDoorCooldown, "door cooldown");
                validTimer(actor.mLowProcessTimer, "low-process timer");
                validTimer(actor.mNextLowProcessTick, "next low-process tick");
                validatePosition(actor.mDestinationPosition);
                validatePosition(actor.mLastValidPosition);
                if (actor.mHasDestination && actor.mDestinationCell.isNull())
                    throw std::runtime_error("TES4 actor AI destination has no destination cell");
                if (static_cast<std::uint8_t>(actor.mConditionResult)
                    > static_cast<std::uint8_t>(ConditionResult::Unsupported))
                    throw std::runtime_error("Invalid TES4 actor AI condition result");
                if (actor.mScheduleWindow
                    && (!validCalendar(actor.mScheduleWindow->mStart)
                        || !validCalendar(actor.mScheduleWindow->mEnd)
                        || !std::isfinite(actor.mScheduleWindow->mDurationHours)
                        || actor.mScheduleWindow->mDurationHours < 0.0))
                    throw std::runtime_error("Invalid TES4 actor AI schedule window");
                if (static_cast<std::uint8_t>(actor.mSource) > static_cast<std::uint8_t>(PackageSource::Script)
                    || (actor.mSource != PackageSource::None
                        && static_cast<std::uint8_t>(actor.mPackageType)
                        > static_cast<std::uint8_t>(AIPackageType::Pursue))
                    || static_cast<std::uint16_t>(actor.mProcedure) > static_cast<std::uint16_t>(PackageProcedure::Pursue)
                    || static_cast<std::uint8_t>(actor.mPhase) > static_cast<std::uint8_t>(PackagePhase::Stalled)
                    || static_cast<std::uint8_t>(actor.mTier) > static_cast<std::uint8_t>(ProcessTier::Low)
                    || static_cast<std::uint8_t>(actor.mBoundary) > static_cast<std::uint8_t>(PhaseBoundary::ReadyForDialogue))
                    throw std::runtime_error("Invalid TES4 actor AI enum value");
            }

            for (const auto& [pair, day] : mDailyPackageCompletions)
                if (!actorKeys.contains(pair.first) || !pair.second.isContent()
                    || ESM::FormKey::deserialize(pair.second.serialize()) != pair.second
                    || !validCalendar(day) || day.mHour != 0.0)
                    throw std::runtime_error("Invalid daily package completion identity or day");

            std::set<std::pair<ESM::FormKey, std::uint32_t>> pathPoints;
            for (const RuntimePathPointState& point : mPathPoints)
            {
                if (point.mPathgrid.isNull() || !pathPoints.emplace(point.mPathgrid, point.mNode).second)
                    throw std::runtime_error("Invalid or duplicate TES4 path-point overlay");
            }

            std::set<std::pair<ESM::FormKey, ESM::FormKey>> companionPairs;
            std::map<ESM::FormKey, std::vector<ESM::FormKey>> companionEdges;
            for (const RuntimeCompanionRelation& relation : mCompanions)
            {
                if (relation.mLeader.isNull() || relation.mMember.isNull() || relation.mGroup.isNull()
                    || relation.mLeader == relation.mMember
                    || (relation.mFormationIndex < -1)
                    || (!relation.mSideWith.isNull() && relation.mSideWith == relation.mLeader)
                    || !companionPairs.emplace(relation.mLeader, relation.mMember).second)
                    throw std::runtime_error("Invalid or duplicate TES4 companion relation");
                if (const auto member = actorAiByKey.find(relation.mMember); member != actorAiByKey.end())
                {
                    if ((!member->second->mTarget.isNull() && member->second->mTarget != relation.mLeader)
                        || (!member->second->mCompanionGroup.isNull()
                            && member->second->mCompanionGroup != relation.mGroup)
                        || member->second->mCompanionSideWith != relation.mSideWith)
                        throw std::runtime_error("TES4 companion relation is not reciprocal in actor AI state");
                }
                companionEdges[relation.mLeader].push_back(relation.mMember);
            }
            std::map<ESM::FormKey, std::uint8_t> visit;
            std::function<bool(const ESM::FormKey&)> hasCycle = [&](const ESM::FormKey& key) -> bool {
                auto& mark = visit[key];
                if (mark == 1)
                    return true;
                if (mark == 2)
                    return false;
                mark = 1;
                const auto found = companionEdges.find(key);
                if (found != companionEdges.end())
                    for (const ESM::FormKey& member : found->second)
                        if (hasCycle(member))
                            return true;
                mark = 2;
                return false;
            };
            for (const auto& [leader, members] : companionEdges)
                if (hasCycle(leader))
                    throw std::runtime_error("TES4 companion relations contain a cycle");

            // ACHR.XHRS records the actor's last horse. Its previous rider
            // keeps that history even if the player subsequently takes it.
            // Only the current occupant has an exclusive claim to the saddle.
            std::set<ESM::FormKey> occupiedHorses;
            std::set<ESM::FormKey> riders;
            for (const RuntimeMountRelation& relation : mMounts)
            {
                if (relation.mHorse.isNull() || relation.mRider.isNull() || relation.mHorse == relation.mRider
                    || (relation.mMounted && !occupiedHorses.insert(relation.mHorse).second)
                    || !riders.insert(relation.mRider).second)
                    throw std::runtime_error("Invalid or duplicate TES4 mount relation");

                const auto horse = actorAiByKey.find(relation.mHorse);
                const auto rider = actorAiByKey.find(relation.mRider);
                if (relation.mMounted)
                {
                    if ((horse != actorAiByKey.end() && horse->second->mRider != relation.mRider)
                        || (rider != actorAiByKey.end() && rider->second->mMount != relation.mHorse))
                        throw std::runtime_error("TES4 mounted relation is not reciprocal in actor AI state");
                }
                else if ((horse != actorAiByKey.end() && horse->second->mRider == relation.mRider)
                    || (rider != actorAiByKey.end() && rider->second->mMount == relation.mHorse))
                    throw std::runtime_error("TES4 inactive mount relation has active actor AI state");
            }

            // Actor state is authoritative while an actor is loaded.  A
            // relation may refer to an unloaded actor, so only validate the
            // reciprocal side when that side is present in this save chunk.
            for (const auto& [key, actor] : actorAiByKey)
            {
                if (!actor->mMount.isNull())
                {
                    const auto horse = actorAiByKey.find(actor->mMount);
                    if (horse != actorAiByKey.end() && horse->second->mRider != key)
                        throw std::runtime_error("TES4 actor mount state is not reciprocal");
                }
                if (!actor->mRider.isNull())
                {
                    const auto rider = actorAiByKey.find(actor->mRider);
                    if (rider != actorAiByKey.end() && rider->second->mMount != key)
                        throw std::runtime_error("TES4 actor rider state is not reciprocal");
                }
            }

            std::set<std::pair<ESM::FormKey, ESM::FormKey>> detectionPairs;
            for (const RuntimeDetectionVector& vector : mDetectionVectors)
            {
                if (vector.mObserver.isNull() || vector.mTarget.isNull() || vector.mObserver == vector.mTarget
                    || !detectionPairs.emplace(vector.mObserver, vector.mTarget).second
                    || !std::isfinite(vector.mScore) || vector.mScore < 0.0 || vector.mScore > ESM4::MaxDetectionScore
                    || (vector.mDetected && !vector.mLineOfSight))
                    throw std::runtime_error("Invalid or duplicate TES4 detection vector");
            }
        }
    }
}
