#include "actorvalues.hpp"

#include <components/esm4/actorvalueids.hpp>
#include "actorstats.hpp"

#include <cmath>
#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>

namespace ESM4
{
    namespace
    {
        void validateOwner(ActorValueOwner owner)
        {
            if (owner != ActorValueOwner::Player && owner != ActorValueOwner::NonPlayer)
                throw std::invalid_argument("invalid native actor-value owner");
        }

        float stored(double value)
        {
            const float result = static_cast<float>(value);
            if (!std::isfinite(result))
                throw std::invalid_argument("native actor-value composition overflow");
            return result;
        }

        std::int32_t truncated(double value)
        {
            value = std::trunc(value);
            if (!std::isfinite(value) || value < std::numeric_limits<std::int32_t>::min()
                || value > std::numeric_limits<std::int32_t>::max())
                throw std::invalid_argument("native actor-value integer overflow");
            return static_cast<std::int32_t>(value);
        }
    }

    std::array<ActorValueModifiers, AV::Count> initialActorValueModifierStorage(
        ActorValueOwner owner, ActorValueProcess process)
    {
        validateOwner(owner);
        if (process != ActorValueProcess::Low && process != ActorValueProcess::Active)
            throw std::invalid_argument("invalid native actor-value initial process");
        std::array<ActorValueModifiers, AV::Count> result{};
        if (owner == ActorValueOwner::Player)
            result.fill({0.f, 0.f, 0.f});
        else
            for (const auto av : {AV::Magicka, AV::Fatigue})
                result[av] = {
                    process == ActorValueProcess::Active ? std::optional(0.f) : std::nullopt, 0.f, 0.f};
        return result;
    }

    std::optional<std::uint8_t> actorValueIndex(std::string_view name)
    {
        static constexpr auto names = [] {
            std::array<std::string_view, AV::Count> result{};
#define ESM4_ACTOR_VALUE(name, id) result[AV::name] = #name;
#include <components/esm4/actorvalueids.inc>
#undef ESM4_ACTOR_VALUE
            return result;
        }();
        static_assert(std::none_of(names.begin(), names.end(), [](auto entry) { return entry.empty(); }));
        for (std::uint8_t i = 0; i < names.size(); ++i)
            if (std::equal(name.begin(), name.end(), names[i].begin(), names[i].end(), [](char a, char b) {
                    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; };
                    return lower(a) == lower(b);
                }))
                return i;
        return std::nullopt;
    }

    void validateActorValueState(const ActorValueState& state)
    {
        if (!std::isfinite(state.mBase))
            throw std::invalid_argument("nonfinite native actor-value base");
        for (const auto& value : state.mModifiers)
            if (value && !std::isfinite(*value))
                throw std::invalid_argument("nonfinite native actor-value modifier");
    }

    float composeActorValue(const ActorValueState& state, ActorValueOwner owner, ActorValueProcess process)
    {
        validateActorValueState(state);
        validateOwner(owner);
        if (process != ActorValueProcess::Low && process != ActorValueProcess::Active)
            throw std::invalid_argument("invalid native actor-value process");
        const double maximum = state.mModifiers[0].value_or(0.f);
        const double script = state.mModifiers[1].value_or(0.f);
        const double damage = state.mModifiers[2].value_or(0.f);
        if (owner == ActorValueOwner::Player)
            return stored(double(state.mBase) + maximum + script + damage);
        const float low = stored(double(state.mBase) + script + damage);
        return process == ActorValueProcess::Low ? low : stored(double(low) + maximum);
    }

    float composeNonPlayerActorValue(std::int32_t base, const ActorValueModifiers& modifiers,
        ActorValueProcess process)
    {
        validateActorValueState({0, modifiers});
        if (process != ActorValueProcess::Low && process != ActorValueProcess::Active)
            throw std::invalid_argument("invalid native actor-value process");
        const float low = stored(double(base) + modifiers[1].value_or(0.f) + modifiers[2].value_or(0.f));
        return process == ActorValueProcess::Low ? low : stored(double(low) + modifiers[0].value_or(0.f));
    }

    ActorValueState changeActorValueModifier(
        const ActorValueState& state, ActorValueOwner owner, std::uint8_t actorValue,
        ActorValueModifier modifier, float delta)
    {
        validateActorValueState(state);
        validateOwner(owner);
        if (actorValue >= AV::Count)
            throw std::invalid_argument("invalid native actor-value index");
        const auto index = static_cast<unsigned>(modifier);
        if (index >= state.mModifiers.size())
            throw std::invalid_argument("invalid native actor-value modifier category");
        ActorValueState result = state;
        const bool allowPositive = modifier != ActorValueModifier::Damage;
        if (owner == ActorValueOwner::Player)
            result.mModifiers[index] = addActorValueModifier(state.mModifiers[index].value_or(0.f), delta, allowPositive);
        else if (actorValue == AV::Magicka || actorValue == AV::Fatigue)
        {
            // Native ActorValues owns permanent Magicka/Fatigue nodes. Its
            // remove-zero path writes +0 into them instead of freeing them.
            // Missing entries in staged old saves represent constructor zero.
            const float updated = addActorValueModifier(state.mModifiers[index].value_or(0.f), delta, allowPositive);
            result.mModifiers[index] = updated == 0.f ? 0.f : updated;
        }
        else
            result.mModifiers[index] = addSparseActorValueModifier(state.mModifiers[index], delta, allowPositive);
        return result;
    }

    ActorValueState resetResurrectionModifiers(
        const ActorValueState& state, ActorValueOwner owner, std::uint8_t actorValue)
    {
        validateActorValueState(state);
        validateOwner(owner);
        if (actorValue >= AV::Count)
            throw std::invalid_argument("invalid native actor-value index");
        ActorValueState result = state;
        if (owner == ActorValueOwner::Player)
        {
            if (actorValue >= AV::Health && actorValue <= AV::Fatigue)
                result.mModifiers[2] = 0.f;
        }
        else
        {
            result.mModifiers = {};
            if (actorValue == AV::Magicka || actorValue == AV::Fatigue)
            {
                result.mModifiers[1] = state.mModifiers[1].value_or(0.f);
                result.mModifiers[2] = 0.f;
            }
        }
        return result;
    }

    std::int32_t composeIntegerActorValue(std::int32_t base, const ActorValueModifiers& modifiers,
        ActorValueOwner owner, ActorValueProcess process)
    {
        validateActorValueState({0, modifiers});
        validateOwner(owner);
        if (process != ActorValueProcess::Low && process != ActorValueProcess::Active)
            throw std::invalid_argument("invalid native actor-value process");
        const double maximum = modifiers[0].value_or(0.f);
        const double script = modifiers[1].value_or(0.f);
        const double damage = modifiers[2].value_or(0.f);
        if (owner == ActorValueOwner::Player)
            return truncated(double(base) + maximum + script + damage);
        const auto low = truncated(double(base) + script + damage);
        return process == ActorValueProcess::Low ? low : truncated(double(low) + maximum);
    }

    float composePlayerReferenceCounter(std::int32_t base, const ActorValueModifiers& modifiers)
    {
        validateActorValueState({0, modifiers});
        return stored(double(base) + modifiers[0].value_or(0.f)
            + modifiers[1].value_or(0.f) + modifiers[2].value_or(0.f));
    }

    std::int32_t composePlayerReferenceCounterInteger(std::int32_t base, const ActorValueModifiers& modifiers)
    {
        validateActorValueState({0, modifiers});
        const auto rounded = convertActorBaseFloat(static_cast<float>(base), ActorValueConversionMode::Sse);
        const double result = std::trunc(double(rounded) + modifiers[0].value_or(0.f)
            + modifiers[1].value_or(0.f) + modifiers[2].value_or(0.f));
        // The reviewed modern CRT branch returns this sentinel on overflow.
        if (result < std::numeric_limits<std::int32_t>::min()
            || result > std::numeric_limits<std::int32_t>::max())
            return std::numeric_limits<std::int32_t>::min();
        return static_cast<std::int32_t>(result);
    }

    PlayerReputationState modifyPlayerInfamy(const PlayerReputationState& state, std::int32_t delta)
    {
        auto result = state;
        result.mInfamy = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(state.mInfamy)
            + static_cast<std::uint32_t>(delta));
        result.mBountyAccumulator = 0; // Original ModPCInfamy, including delta zero.
        return result;
    }

    PlayerReputationState modifyPlayerFame(const PlayerReputationState& state, std::int32_t delta)
    {
        auto result = state;
        result.mFame = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(state.mFame)
            + static_cast<std::uint32_t>(delta));
        return result;
    }

    std::int32_t actorBaseValueInteger(const ActorBaseValueSet& value)
    {
        return std::visit([](auto storedValue) { return truncated(double(storedValue)); }, value.mValue);
    }

    std::int32_t convertActorBaseFloat(float requested, ActorValueConversionMode mode)
    {
        if (!std::isfinite(requested)
            || (mode != ActorValueConversionMode::NonSse && mode != ActorValueConversionMode::Sse))
            throw std::invalid_argument("invalid native float base conversion");
        const double value = requested;
        if (mode == ActorValueConversionMode::Sse)
        {
            if (value < -0x1p31 || value >= 0x1p31)
                return std::numeric_limits<std::int32_t>::min();
            return static_cast<std::int32_t>(value);
        }
        if (value < -0x1p63 || value >= 0x1p63)
            return 0;
        const auto integer = static_cast<std::int64_t>(value);
        return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(integer)));
    }

    std::optional<ActorBaseValueSet> prepareActorBaseValueFloatSet(
        ActorBaseKind kind, std::uint8_t actorValue, float requested, ActorValueConversionMode mode)
    {
        return prepareActorBaseValueSet(kind, actorValue, convertActorBaseFloat(requested, mode));
    }

    std::optional<ActorBaseValueSet> prepareActorBaseValueFloatMod(
        ActorBaseKind kind, std::uint8_t actorValue, std::int32_t current, float delta, ActorValueConversionMode mode)
    {
        if (!std::isfinite(delta))
            throw std::invalid_argument("nonfinite native float base modifier");
        // Form getter 51E790 leaves its int32 result exact in x87; ModAV
        // 51E810 adds the float delta before its first float store. Casting
        // current to float before this addition loses observable precision.
        return prepareActorBaseValueFloatSet(kind, actorValue, stored(double(current) + double(delta)), mode);
    }

    std::optional<ActorBaseValueSet> prepareActorBaseValueSet(
        ActorBaseKind kind, std::uint8_t actorValue, std::int32_t requested)
    {
        if ((kind != ActorBaseKind::Npc && kind != ActorBaseKind::Creature) || actorValue >= AV::Count)
            throw std::invalid_argument("invalid native base actor-value setter");
        if (actorValue == AV::Encumbrance || (actorValue >= AV::Bounty && actorValue <= AV::Infamy))
            return std::nullopt;
        if (kind == ActorBaseKind::Creature && AV::isSkill(actorValue))
            actorValue = actorValue <= AV::HeavyArmor || actorValue == AV::Marksman ? AV::Armorer
                : actorValue <= AV::Restoration ? AV::Alchemy : AV::Acrobatics;
        if (AV::isAttribute(actorValue) || (actorValue >= AV::Armorer && actorValue <= AV::Responsibility))
            return ActorBaseValueSet{actorValue, std::int32_t(static_cast<std::uint8_t>(requested))};
        if (actorValue == AV::Magicka || actorValue == AV::Fatigue)
            return ActorBaseValueSet{actorValue, std::int32_t(static_cast<std::uint16_t>(requested))};
        if (actorValue == AV::Health)
            return ActorBaseValueSet{actorValue, requested};
        return ActorBaseValueSet{actorValue, static_cast<float>(requested)};
    }

    float forceActorValueDelta(std::int32_t requested, float current)
    {
        if (!std::isfinite(current))
            throw std::invalid_argument("nonfinite native ForceAV current value");
        return stored(double(requested) - current);
    }

    bool actorValueModifierRequestAllowed(ActorValueOwner owner, std::uint8_t value,
        float requestedDelta, const ActorValueCommandPolicy& policy)
    {
        validateOwner(owner);
        if (value >= AV::Count || !std::isfinite(requestedDelta))
            throw std::invalid_argument("invalid native modifier request");
        return !(requestedDelta < 0 && ((owner == ActorValueOwner::Player && policy.mGodMode
                && value >= AV::Health && value <= AV::Fatigue)
            || (owner == ActorValueOwner::NonPlayer && value == AV::Fatigue && !policy.mCanSpendFatigue)));
    }

    std::optional<ActorValueCommandChange> prepareActorValueModifierCommand(ActorValueOwner owner,
        std::uint8_t value, ActorValueCommand command, ActorValueCommandSource source,
        std::int32_t requested, float current, const ActorValueCommandPolicy& policy)
    {
        if ((owner != ActorValueOwner::Player && owner != ActorValueOwner::NonPlayer) || value >= AV::Count
            || (command != ActorValueCommand::Mod && command != ActorValueCommand::Force)
            || (source != ActorValueCommandSource::Script && source != ActorValueCommandSource::Console))
            throw std::invalid_argument("invalid native modifier command");
        const float raw = command == ActorValueCommand::Force
            ? forceActorValueDelta(requested, current) : static_cast<float>(requested);
        // Eligibility precedes the integer wrapper's conversion. A positive
        // request rounded beyond int32 can become negative after this gate.
        if (!actorValueModifierRequestAllowed(owner, value, raw, policy))
            return std::nullopt;
        // Both original CPU conversion paths return INT_MIN for rounded 2^31.
        // Other int32 inputs round to an exactly integral, in-range float.
        const float delta = command == ActorValueCommand::Mod && raw == 0x1p31f ? -0x1p31f : raw;
        return ActorValueCommandChange{source == ActorValueCommandSource::Console
                ? ActorValueModifier::Damage : ActorValueModifier::Script,
            delta, value == AV::Health && delta < 0};
    }

    float actorMagickaScale(float multiplier)
    {
        if (!std::isfinite(multiplier))
            throw std::invalid_argument("nonfinite native magicka multiplier");
        const float scale = stored(double(multiplier) / 10.0);
        return scale == 0.f ? 1.f : scale;
    }

    float scaleNpcMagicka(float processValue, float multiplier)
    {
        if (!std::isfinite(processValue))
            throw std::invalid_argument("nonfinite native process magicka");
        return stored(double(processValue) * actorMagickaScale(multiplier));
    }

    std::int32_t scaleNpcIntegerMagicka(std::int32_t processValue, float multiplier)
    {
        return truncated(double(processValue) * actorMagickaScale(multiplier));
    }

    float dynamicActorValueMaximum(std::int32_t base, float maximumModifier,
        ActorValueOwner owner, ActorValueProcess process)
    {
        validateOwner(owner);
        if (process != ActorValueProcess::Low && process != ActorValueProcess::Active)
            throw std::invalid_argument("invalid native actor-value process");
        if (!std::isfinite(maximumModifier))
            throw std::invalid_argument("nonfinite native maximum modifier");
        const bool useMaximum = owner == ActorValueOwner::Player || process == ActorValueProcess::Active;
        return stored(double(base) + (useMaximum ? maximumModifier : 0.f));
    }

    float calculatePlayerDynamicBaseValue(
        const PlayerDynamicBaseInput& input, const PlayerDynamicBaseSettings& settings)
    {
        for (const float value : {settings.mHealthMultiplier, settings.mMagickaMultiplier,
                 settings.mStrengthEncumbranceMultiplier, input.mMagickaMultiplier})
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite native player dynamic base input");
        const auto integerAdjustment = [](double value) { return static_cast<float>(truncated(value)); };
        const auto& attributes = input.mCurrentAttributes;
        float adjustment;
        float scale = 1.f;
        switch (input.mValue)
        {
            case DynamicActorValue::Health:
                adjustment = integerAdjustment(double(attributes[ESM4::AV::Endurance]) * settings.mHealthMultiplier);
                break;
            case DynamicActorValue::Magicka:
                adjustment = integerAdjustment(double(attributes[ESM4::AV::Intelligence]) * settings.mMagickaMultiplier
                    + attributes[ESM4::AV::Intelligence]);
                scale = actorMagickaScale(input.mMagickaMultiplier);
                break;
            case DynamicActorValue::Fatigue:
            {
                // Original ADD instructions wrap before FILD and the float store.
                const std::uint32_t sum = std::uint32_t(attributes[ESM4::AV::Strength])
                    + std::uint32_t(attributes[ESM4::AV::Willpower]) + std::uint32_t(attributes[ESM4::AV::Agility])
                    + std::uint32_t(attributes[ESM4::AV::Endurance]);
                adjustment = static_cast<float>(std::bit_cast<std::int32_t>(sum));
                break;
            }
            case DynamicActorValue::Encumbrance:
                adjustment = std::max(0.f, stored(double(static_cast<float>(attributes[ESM4::AV::Strength]))
                    * settings.mStrengthEncumbranceMultiplier));
                break;
            default:
                throw std::invalid_argument("unsupported native player dynamic base actor value");
        }
        return stored((double(input.mFormValue) + adjustment) * scale);
    }
}
