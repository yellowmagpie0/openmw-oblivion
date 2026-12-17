#include <components/esm4/actorvalueids.hpp>
#include "combatprojection.hpp"
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace MWMechanics
{
    using namespace CombatDetail;

    bool OblivionCombatService::applyTrapImpact(const MWWorld::Ptr& actor, MWWorld::Player* player,
        float damage, const std::array<float, 3>& incomingVelocity, float pushback, bool essential,
        const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode)
    {
        if (!std::isfinite(damage) || damage < 0 || !std::isfinite(pushback)
            || std::any_of(incomingVelocity.begin(), incomingVelocity.end(), [](float v) { return !std::isfinite(v); })
            || (player && player->getPlayer() != actor))
            throw std::invalid_argument("invalid environmental trap impact");
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* life = findActorLife(key);
        if (!life) throw std::invalid_argument("trap impact requires actor lifecycle ownership");
        if (damage == 0 || life->mPhase == ESM4::ActorLifePhase::Dead || (player && godMode)) return false;
        decltype(mActorKnockback) prepared;
        if (pushback > 0)
        {
            const auto previous = actorKnockback(key).value_or(ESM4::TimedKnockbackState{});
            // Original noncontinuous controller branch caps force at1000 and
            // passes duration0.5 to8907A0, the shared timed knockback setter.
            const auto vector = ESM4::nativeKnockbackVector(incomingVelocity, std::min(pushback, 1000.f));
            const auto pulse = ESM4::replaceNativeKnockback(previous, vector, .5f);
            if (pulse != ESM4::TimedKnockbackState{}) prepared.emplace(key, pulse);
        }
        const bool changed = player
            ? changePlayerHealth(*player, -damage, {}, essential, recovery, playerBase, godMode)
            : changeNonPlayerHealth(actor, -damage, {}, essential, recovery);
        if (changed && !prepared.empty())
        {
            const auto found = mActorKnockback.find(key);
            if (found == mActorKnockback.end()) mActorKnockback.insert(prepared.extract(prepared.begin()));
            else found->second = prepared.begin()->second;
        }
        return changed;
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::prepareBreathUpdate(
        const ESM4::RuntimeActorValues& values, float duration, bool needsAir, float potionWaterBreathing,
        const ESM4::SwimBreathSettings& settings, std::uint16_t waterDamagePerSecond) const
    {
        if (!std::isfinite(duration) || duration < 0.f)
            throw std::invalid_argument("invalid native breath frame duration");
        ESM4::validateSwimBreathSettings(settings);
        const auto* life = findActorLife(values.mActor);
        if (!life)
            throw std::invalid_argument("native breath update requires initialized lifecycle");
        if (life->mPhase == ESM4::ActorLifePhase::Dead)
            return std::nullopt;
        const auto integer = [&](std::uint8_t value) {
            return values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::composeIntegerActorValue(ESM4::combatBaseValue(values.mValues[value].mBase),
                    values.mValues[value].mModifiers, values.mOwner, values.mProcess)
                : nonPlayerInteger(values, value, findActorBase(values.mBase));
        };
        const float maximum = ESM4::swimBreathMaximum(integer(ESM4::AV::Endurance), settings);
        // WATR contact starts at the feet, independently of submersion or
        // Water Breathing. Combine it with drowning in one health transaction.
        constexpr float fullResistance = 100.f;
        const float contact = waterDamagePerSecond == 0 ? 0.f
                                                        : waterDamagePerSecond * duration
                * std::max(0.f, 1.f - integer(ESM4::AV::ResistWaterDamage) / fullResistance);
        if (!std::isfinite(contact))
            throw std::overflow_error("water contact damage overflow");
        if (!needsAir)
            return OblivionBreathUpdateResult{maximum, maximum, contact, false};
        // Original HighProcess construction/reset stores 20 at process+238.
        // Older native saves have no timer until this process is first adopted.
        constexpr float initialBreathSeconds = 20.f;
        const bool waterBreathing = static_cast<float>(integer(ESM4::AV::WaterBreathing)) + potionWaterBreathing != 0.f;
        const auto update = ESM4::updateSwimBreath(
            findActorBreath(values.mActor).value_or(initialBreathSeconds), maximum, duration, waterBreathing);
        const float damage = update.mDrowning
            ? ESM4::drowningDamage(ESM4::combatBaseValue(values.mValues[ESM4::AV::Health].mBase), duration, settings)
            : 0.f;
        return OblivionBreathUpdateResult{update.mRemaining, maximum, damage + contact, update.mDrowning};
    }

    void OblivionCombatService::publishBreathUpdate(const MWWorld::Ptr& actor, MWWorld::Player* player,
        const ESM::FormKey& key, const OblivionBreathUpdateResult& update, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, const ESM4::PlayerDynamicBaseSettings& playerBase)
    {
        const auto found = mActorBreath.find(key);
        std::map<ESM::FormKey, float> prepared;
        if (found == mActorBreath.end())
        {
            // Allocate only on adoption, before the fallible Health transition.
            prepared = mActorBreath;
            prepared.emplace(key, update.mRemaining);
        }
        if (update.mDamage > 0.f)
        {
            if (player)
                changePlayerHealth(*player, -update.mDamage, {}, essential, recovery, playerBase);
            else
                changeNonPlayerHealth(actor, -update.mDamage, {}, essential, recovery);
        }
        // No callbacks occur inside the Health transaction. Existing timer writes
        // and prepared-map swaps cannot fail after its publication.
        if (found != mActorBreath.end())
            found->second = update.mRemaining;
        else
            mActorBreath.swap(prepared);
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::updateNonPlayerBreath(
        const MWWorld::Ptr& actor, float duration, bool needsAir, bool essential,
        const ESM4::SwimBreathSettings& settings, const ESM4::EssentialRecoverySettings& recovery,
        std::uint16_t waterDamagePerSecond)
    {
        const auto& values = nonPlayerValues(actor);
        const auto update = prepareBreathUpdate(values, duration, needsAir, 0.f, settings, waterDamagePerSecond);
        if (update)
            publishBreathUpdate(actor, nullptr, values.mActor, *update, essential, recovery, {});
        return update;
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::updatePlayerBreath(
        MWWorld::Player& player, float duration, bool needsAir, bool essential,
        const ESM4::SwimBreathSettings& settings, const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode, std::uint16_t waterDamagePerSecond)
    {
        const auto& values = playerValues();
        const auto update = prepareBreathUpdate(values, duration, needsAir && !godMode,
            MWWorld::oblivionPotionWaterBreathing(player.getPlayer()), settings, godMode ? 0 : waterDamagePerSecond);
        if (update)
            publishBreathUpdate(player.getPlayer(), &player, values.mActor, *update, essential, recovery, playerBase);
        return update;
    }
}
