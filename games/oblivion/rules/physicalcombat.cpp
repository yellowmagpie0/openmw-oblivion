#include <games/oblivion/rules/actiontiming.hpp>
#include <games/oblivion/rules/locomotiongroups.hpp>
#include <components/esm4/actorvalueids.hpp>
#include "characterdefaults.hpp"
#include <components/esm4/weapontype.hpp>
#include <components/esm4/randomdraw.hpp>
#include "sequencegroup.hpp"
#include <games/oblivion/rules/processcodes.hpp>
#include "physicalcombat.hpp"
#include "dropplacement.hpp"
#include "nativeclampframe.hpp"
#include "nativesequencedeactivation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace ESM4
{
    namespace
    {
        constexpr float percentScale = 1.f / FullPercent;
        constexpr double effectiveSkillCap = AV::SkillCap;
        constexpr std::uint32_t crtMultiplier = 214013, crtIncrement = 2531011;

        void finite(float value)
        {
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite native physical combat input");
        }
        void nonnegative(float value)
        {
            finite(value);
            if (value < 0)
                throw std::invalid_argument("negative native physical combat factor");
        }
        float checkedFloat(double value)
        {
            if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                throw std::invalid_argument("native physical combat arithmetic overflow");
            return static_cast<float>(value);
        }
        float skillValue(std::int32_t skill, std::int32_t luck, const PhysicalCombatSettings& settings)
        {
            const float luckTerm = checkedFloat(double(luck) * settings.mLuckSkillMultiplier);
            const float adjustment = checkedFloat(double(luckTerm) + settings.mLuckSkillBase);
            return checkedFloat(std::clamp(double(skill) + adjustment, 0.0, effectiveSkillCap));
        }
        float fatigueValue(float ratio, const PhysicalCombatSettings& settings)
        {
            finite(ratio);
            return checkedFloat(settings.mFatigueBase - (1.0 - ratio) * settings.mFatigueMultiplier);
        }
    }

    std::string_view nativeMeleeSwishSound(std::optional<WeaponSwishInput> weapon,
        const WeaponSwishSettings& settings)
    {
        if (!weapon)
            return "WPNSwishHand";
        if (settings.mUseSpeed)
        {
            nonnegative(weapon->mSpeed);
            finite(settings.mMediumSpeedMaximum);
            finite(settings.mLargeSpeedMaximum);
            if (weapon->mSpeed > settings.mMediumSpeedMaximum)
                return "WPNSwishSmall";
            if (weapon->mSpeed < settings.mMediumSpeedMaximum && weapon->mSpeed > settings.mLargeSpeedMaximum)
                return "WPNSwishMedium";
        }
        else
        {
            nonnegative(weapon->mWeight);
            finite(settings.mMediumWeightMinimum);
            finite(settings.mLargeWeightMinimum);
            if (weapon->mWeight < settings.mMediumWeightMinimum)
                return "WPNSwishSmall";
            if (weapon->mWeight > settings.mMediumWeightMinimum && weapon->mWeight < settings.mLargeWeightMinimum)
                return "WPNSwishMedium";
        }
        return "WPNSwishLarge";
    }

    std::array<std::string_view, 3> nativeNpcMeleeHitSounds(const NpcMeleeHitSoundInput& input)
    {
        return nativeMeleeHitSounds(input, std::nullopt);
    }

    std::array<std::string_view, 3> nativeMeleeHitSounds(
        const NpcMeleeHitSoundInput& input, std::optional<std::uint8_t> creatureActorByte)
    {
        std::array<std::string_view, 3> result{};
        bool shield = false;
        if (input.mArmorClass >= 0)
            result[0] = input.mArmorClass == 0 ? "PHYArmorHitLight" : "PHYArmorHitHeavy";
        else if (input.mShieldClass == 0 || input.mShieldClass == 1)
        {
            result[0] = input.mShieldClass == 0 ? "WPNBlockShieldLight" : "WPNBlockShieldHeavy";
            shield = true;
        }
        const bool bone = creatureActorByte && *creatureActorByte == 2;
        if (!input.mSuppressBodySound)
            result[1] = bone ? "PHYDamageBone" : creatureActorByte ? "PHYDamageFur" : "PHYDamageFlesh";
        const bool flesh = !input.mSuppressBodySound && !bone && !shield;
        switch (input.mWeaponType)
        {
            case WeaponType::BladeOneHand:
            case WeaponType::BladeTwoHand:
                result[2] = input.mEnchantedWeaponSound ? "WPNHitBladeFleshEnchanted"
                    : flesh ? "WPNHitBladeFlesh" : "WPNHitBlade";
                break;
            case WeaponType::BluntOneHand:
            case WeaponType::BluntTwoHand:
                result[2] = input.mEnchantedWeaponSound ? "WPNHitBluntFleshEnchanted"
                    : flesh ? "WPNHitBluntFlesh" : "WPNHitBlunt";
                break;
            case WeaponType::Bow:
                result[2] = "WPNHitArrow";
                break;
            default:
                result[2] = "WPNHitHand";
                break;
        }
        return result;
    }

    std::array<std::string_view, 2> nativeMeleeBlockSounds(std::int32_t attackerWeaponType,
        std::int32_t defenderWeaponType, bool enchantedWeaponSound)
    {
        const auto layer = [](std::int32_t type, bool enchanted) -> std::string_view {
            switch (type)
            {
                case WeaponType::BareHands: return "WPNBlockHand";
                case WeaponType::BladeOneHand:
                case WeaponType::BladeTwoHand: return enchanted ? "WPNHitBladeEnchanted" : "WPNBlockBlade";
                case WeaponType::BluntOneHand:
                case WeaponType::BluntTwoHand: return enchanted ? "WPNHitBluntEnchanted" : "WPNBlockBlunt";
                case WeaponType::Staff: return "WPNBlockStaff";
                case WeaponType::Bow: return "WPNBlockBow";
                default: return {};
            }
        };
        return {layer(attackerWeaponType, enchantedWeaponSound), layer(defenderWeaponType, false)};
    }

    bool nativeAttackAirborne(std::optional<std::uint8_t> animationGroup,
        std::optional<std::uint32_t> characterState)
    {
        return (animationGroup && *animationGroup >= MotionState::FirstJumpGroup
                   && *animationGroup <= MotionState::LastJumpGroup)
            || characterState == MotionState::Airborne;
    }

    static std::optional<std::uint16_t> nativeSequenceGroup(
        std::string_view sequenceName, std::string_view resourceBasename,
        std::span<const std::pair<std::string_view, std::uint16_t>> names)
    {
        const auto prefix = [](std::string_view text, std::string_view expected) {
            if (text.size() < expected.size()) return false;
            for (std::size_t i = 0; i < expected.size(); ++i)
            {
                const auto c = text[i];
                if ((c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) != expected[i]) return false;
            }
            return true;
        };
        sequenceName = sequenceName.substr(0, sequenceName.find('\0'));
        sequenceName = sequenceName.substr(0, sequenceName.find('_'));
        std::optional<std::uint16_t> base;
        for (const auto& [name, group] : names)
            if (sequenceName.size() == name.size() && prefix(sequenceName, name)) base = group;
        if (!base) return {};
        resourceBasename = resourceBasename.substr(0, resourceBasename.find('\0'));
        if (resourceBasename.find_first_of("/\\") != std::string_view::npos)
            throw std::invalid_argument("native sequence prefix parser requires a resource basename");
        std::uint16_t movement = 0, family = 0;
        for (std::uint16_t i = 1; i < SequenceGroup::Movements.size(); ++i)
            if (prefix(resourceBasename, SequenceGroup::Movements[i]))
            {
                movement = i;
                resourceBasename.remove_prefix(SequenceGroup::Movements[i].size());
                break;
            }
        for (std::uint16_t i = 1; i < SequenceGroup::Families.size(); ++i)
            if (prefix(resourceBasename, SequenceGroup::Families[i]))
            {
                family = i;
                break;
            }
        return SequenceGroup::pack(movement, family, *base);
    }

    std::optional<std::uint16_t> nativeGetUpSequenceGroup(std::string_view sequenceName)
    {
        constexpr std::array<std::pair<std::string_view, std::uint16_t>, 1> names{
            { { "specialidle", SequenceGroup::SpecialIdle } }
        };
        return nativeSequenceGroup(sequenceName, "", names);
    }

    std::optional<std::uint16_t> nativeReactionSequenceGroup(
        std::string_view sequenceName, std::string_view resourceBasename)
    {
        constexpr std::array<std::pair<std::string_view, std::uint16_t>, 3> names{
            { { "blockhit", SequenceGroup::BlockHit }, { "recoil", SequenceGroup::Recoil },
                { "stagger", SequenceGroup::Stagger } }
        };
        return nativeSequenceGroup(sequenceName, resourceBasename, names);
    }

    std::optional<std::uint16_t> nativeCounterSequenceGroup(
        std::string_view sequenceName, std::string_view resourceBasename)
    {
        constexpr std::array<std::pair<std::string_view, std::uint16_t>, 1> names{
            { { "blockattack", SequenceGroup::BlockAttack } }
        };
        return nativeSequenceGroup(sequenceName, resourceBasename, names);
    }

    std::optional<std::uint16_t> nativeHeldBlockSequenceGroup(
        std::string_view sequenceName, std::string_view resourceBasename)
    {
        constexpr std::array<std::pair<std::string_view, std::uint16_t>, 1> names{
            { { "blockidle", SequenceGroup::BlockIdle } }
        };
        return nativeSequenceGroup(sequenceName, resourceBasename, names);
    }

    std::optional<std::uint16_t> nativeLocomotionSequenceGroup(
        std::string_view sequenceName, std::string_view resourceBasename)
    {
        return nativeSequenceGroup(sequenceName, resourceBasename, SequenceGroup::Locomotion);
    }

    std::uint16_t nativeNpcBlockHitGroup(const NativeNpcBlockHitGroupInput& input)
    {
        using namespace SequenceGroup;
        Family family = input.mWeaponDrawn115 ? HandToHand : Unarmed;
        if ((input.mWeaponDrawn115 || input.mFlag114) && input.mWeaponType)
        {
            constexpr std::array families{ OneHand, TwoHand, OneHand, TwoHand, Staff, Bow };
            static_assert(families.size() == WeaponType::Count);
            if (*input.mWeaponType >= families.size())
                throw std::invalid_argument("unsupported native weapon type for BlockHit");
            family = families[*input.mWeaponType];
        }
        if (input.mShield) family = Unarmed;
        const unsigned movement = input.mMovementFlags & SwimFlag ? Swim
            : input.mMovementFlags & FlyFlag ? Fly : input.mMovementFlags & SneakFlag ? Sneak : Normal;
        return SequenceGroup::pack(movement, family, SequenceGroup::BlockHit);
    }

    static std::optional<std::uint16_t> resolveNativeSequenceGroup(
        std::uint16_t requested, std::span<const std::uint16_t> available)
    {
        const auto base = SequenceGroup::base(requested);
        const auto movement = SequenceGroup::movement(requested);
        const auto family = SequenceGroup::family(requested);
        if (movement >= SequenceGroup::Movements.size() || family >= SequenceGroup::Families.size())
            throw std::invalid_argument("unsupported native reaction group");
        const auto has = [&](std::uint16_t code) {
            return std::find(available.begin(), available.end(), code) != available.end();
        };
        const auto resolve = [&](std::uint16_t mode) -> std::optional<std::uint16_t> {
            const auto code = [&](unsigned weapon) { return SequenceGroup::pack(mode, weapon, base); };
            if (has(code(family))) return code(family);
            if (family == SequenceGroup::Staff && mode != SequenceGroup::Swim && has(code(SequenceGroup::TwoHand)))
                return code(SequenceGroup::TwoHand);
            if (family >= SequenceGroup::TwoHand && has(code(SequenceGroup::OneHand)))
                return code(SequenceGroup::OneHand);
            if (family && has(code(SequenceGroup::Unarmed)))
                return code(SequenceGroup::Unarmed);
            return {};
        };
        if (const auto result = resolve(movement)) return result;
        return movement ? resolve(0) : std::nullopt;
    }

    std::optional<std::uint16_t> resolveNativeReactionSequenceGroup(
        std::uint16_t requested, std::span<const std::uint16_t> available)
    {
        const auto base = SequenceGroup::base(requested);
        if (base != SequenceGroup::BlockHit && base != SequenceGroup::Recoil && base != SequenceGroup::Stagger)
            throw std::invalid_argument("unsupported native reaction group");
        return resolveNativeSequenceGroup(requested, available);
    }

    std::optional<std::uint16_t> resolveNativeCounterSequenceGroup(
        std::uint16_t requested, std::span<const std::uint16_t> available)
    {
        if (SequenceGroup::base(requested) != SequenceGroup::BlockAttack)
            throw std::invalid_argument("unsupported native Counter group");
        return resolveNativeSequenceGroup(requested, available);
    }

    template <std::size_t Size>
    static MeleeKeys<Size> meleeKeyTimes(std::span<const MeleeTextKey> textKeys,
        const std::array<std::string_view, Size>& names)
    {
        for (const auto& key : textKeys)
            finite(key.mTime);
        const auto prefix = [](std::string_view text, std::string_view name) {
            if (text.size() < name.size())
                return false;
            for (std::size_t i = 0; i < name.size(); ++i)
            {
                const auto c = text[i];
                const auto lower = c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
                if (lower != name[i])
                    return false;
            }
            return true;
        };
        MeleeKeys<Size> result;
        for (const auto& key : textKeys)
        {
            auto remaining = key.mText.substr(0, key.mText.find('\0'));
            while (!remaining.empty())
            {
                // Original skips initial CR text to its first LF. Bare CR
                // is not a line separator, and spaces are never trimmed.
                if (remaining.front() == '\r')
                {
                    const auto lf = remaining.find('\n');
                    if (lf == std::string_view::npos)
                        break;
                    remaining.remove_prefix(lf);
                    while (!remaining.empty() && (remaining.front() == '\r' || remaining.front() == '\n'))
                        remaining.remove_prefix(1);
                    if (remaining.empty())
                        break;
                }
                if (result.mMatchedCount < names.size()
                    && prefix(remaining, names[result.mMatchedCount]))
                {
                    // Advance the slot even when the key time is discarded.
                    if (key.mTime > -1)
                        result.mTimes[result.mMatchedCount] = key.mTime;
                    ++result.mMatchedCount;
                }
                const auto lf = remaining.find('\n');
                if (lf == std::string_view::npos)
                    break;
                remaining.remove_prefix(lf);
                while (!remaining.empty() && (remaining.front() == '\r' || remaining.front() == '\n'))
                    remaining.remove_prefix(1);
            }
        }
        return result;
    }

    OrdinaryMeleeKeys ordinaryMeleeKeyTimes(std::span<const MeleeTextKey> textKeys)
    {
        return meleeKeyTimes(textKeys, std::array<std::string_view, 4>{"start", "hit", "a:", "end"});
    }

    PowerMeleeKeys powerMeleeKeyTimes(std::span<const MeleeTextKey> textKeys)
    {
        return meleeKeyTimes(textKeys, std::array<std::string_view, 3>{"start", "hit", "end"});
    }

    PowerMeleeKeys counterMeleeKeyTimes(std::span<const MeleeTextKey> textKeys)
    {
        return meleeKeyTimes(textKeys, std::array<std::string_view, 3>{"start", "attack", "end"});
    }

    ReactionKeys reactionKeyTimes(std::span<const MeleeTextKey> textKeys)
    {
        return meleeKeyTimes(textKeys, std::array<std::string_view, 2>{"start", "end"});
    }

    std::uint8_t meleeBlendFrames(std::span<const MeleeTextKey> textKeys)
    {
        for (const auto& key : textKeys)
            finite(key.mTime);
        std::uint8_t frames = 0;
        constexpr std::string_view prefix = "blend:";
        for (const auto& key : textKeys)
        {
            auto remaining = key.mText.substr(0, key.mText.find('\0'));
            while (!remaining.empty())
            {
                if (remaining.front() == '\r')
                {
                    const auto lf = remaining.find('\n');
                    if (lf == std::string_view::npos)
                        throw std::invalid_argument("unsupported native key with leading bare CR");
                    remaining.remove_prefix(lf);
                    while (!remaining.empty() && (remaining.front() == '\r' || remaining.front() == '\n'))
                        remaining.remove_prefix(1);
                    if (remaining.empty())
                        break;
                }
                bool match = remaining.size() >= prefix.size();
                for (std::size_t i = 0; match && i < prefix.size(); ++i)
                {
                    const auto c = remaining[i];
                    match = (c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) == prefix[i];
                }
                if (match)
                {
                    auto number = remaining.substr(prefix.size());
                    while (!number.empty() && (number.front() == ' '
                        || (number.front() >= '\t' && number.front() <= '\r')))
                        number.remove_prefix(1);
                    const bool negative = !number.empty() && number.front() == '-';
                    if (!number.empty() && (number.front() == '-' || number.front() == '+'))
                        number.remove_prefix(1);
                    std::uint64_t magnitude = 0;
                    const std::uint64_t limit = negative ? 2147483648u : 2147483647u;
                    while (!number.empty() && number.front() >= '0' && number.front() <= '9')
                    {
                        const unsigned digit = number.front() - '0';
                        if (magnitude > (limit - digit) / 10)
                            throw std::invalid_argument("unsupported native Blend integer overflow");
                        magnitude = magnitude * 10 + digit;
                        number.remove_prefix(1);
                    }
                    const auto value = negative ? -static_cast<std::int64_t>(magnitude)
                        : static_cast<std::int64_t>(magnitude);
                    frames = static_cast<std::uint8_t>(value);
                }
                const auto lf = remaining.find('\n');
                if (lf == std::string_view::npos)
                    break;
                remaining.remove_prefix(lf);
                while (!remaining.empty() && (remaining.front() == '\r' || remaining.front() == '\n'))
                    remaining.remove_prefix(1);
            }
        }
        return frames;
    }

    float meleeBlendDuration(std::optional<std::uint8_t> priorFrames,
        std::uint8_t frames, float defaultDuration)
    {
        nonnegative(defaultDuration);
        const auto selected = std::max(priorFrames.value_or(0), frames);
        return selected == 0 ? defaultDuration : checkedFloat(double(selected) / 30.0);
    }

    template <class Phase, std::size_t Size>
    static Phase advanceMeleePhase(Phase phase,
        float sequenceOffset, float animationClock, const std::array<float, Size>& keyTimes)
    {
        const auto index = static_cast<unsigned>(phase);
        if (index >= Size)
            throw std::invalid_argument("invalid native melee phase");
        finite(sequenceOffset);
        finite(animationClock);
        for (float time : keyTimes)
            nonnegative(time);
        if (!std::is_sorted(keyTimes.begin(), keyTimes.end()))
            throw std::invalid_argument("unordered native melee keys");
        if (index == Size - 1)
            return phase;
        const float groupTime = checkedFloat(sequenceOffset + animationClock);
        return groupTime > keyTimes[index + 1]
            ? static_cast<Phase>(index + 1) : phase;
    }

    OrdinaryMeleePhase advanceOrdinaryMeleePhase(OrdinaryMeleePhase phase,
        float sequenceOffset, float animationClock, const std::array<float, 4>& keyTimes)
    {
        return advanceMeleePhase(phase, sequenceOffset, animationClock, keyTimes);
    }

    PowerMeleePhase advancePowerMeleePhase(PowerMeleePhase phase,
        float sequenceOffset, float animationClock, const std::array<float, 3>& keyTimes)
    {
        return advanceMeleePhase(phase, sequenceOffset, animationClock, keyTimes);
    }

    ReactionSlotProgress advanceReactionSlot(bool started, float sequenceOffset,
        float animationClock, const std::array<float, 2>& keyTimes)
    {
        finite(sequenceOffset);
        finite(animationClock);
        for (float time : keyTimes)
            nonnegative(time);
        if (!std::is_sorted(keyTimes.begin(), keyTimes.end()))
            throw std::invalid_argument("unordered native reaction keys");
        const float groupTime = checkedFloat(sequenceOffset + animationClock);
        return {started || groupTime > keyTimes[0], groupTime >= keyTimes[1]};
    }

    float advanceMeleeAnimationClock(float animationClock, float frameDuration)
    {
        finite(animationClock);
        nonnegative(frameDuration);
        return checkedFloat(animationClock + frameDuration);
    }

    float initialMeleeSequenceOffset(float animationClock)
    {
        finite(animationClock);
        return -animationClock;
    }

    float correctMeleeSequenceOffset(float sequenceOffset, float sequenceBegin,
        float playbackSpeed, float frameDuration)
    {
        finite(sequenceOffset);
        finite(sequenceBegin);
        nonnegative(playbackSpeed);
        nonnegative(frameDuration);
        if (playbackSpeed == 0)
            throw std::invalid_argument("zero native melee playback speed");
        const float relative = checkedFloat(sequenceOffset - sequenceBegin);
        const float scaled = checkedFloat(playbackSpeed * frameDuration);
        const float correction = checkedFloat(scaled - frameDuration);
        const float corrected = checkedFloat(correction + relative);
        return checkedFloat(corrected + sequenceBegin);
    }

    MeleeSequenceTiming updateMeleeSequenceTiming(const MeleeSequenceTiming& state,
        float animationClock, float frequency, float begin, float end, std::optional<float> transitionFrame,
        MeleeSequenceCycle cycle)
    {
        finite(animationClock);
        finite(frequency);
        finite(begin);
        finite(end);
        finite(state.mEaseEnd);
        finite(state.mWeightedTime);
        finite(state.mOutputTime);
        if (transitionFrame)
        {
            finite(*transitionFrame);
            if (!state.mEasing)
                throw std::invalid_argument("native transition destination must be easing");
        }
        for (const auto value : {state.mOffset, state.mEaseStart, state.mLastInput})
            if (value)
                finite(*value);
        if (frequency <= 0 || end < begin
            || (cycle != MeleeSequenceCycle::Clamp && cycle != MeleeSequenceCycle::Loop))
            throw std::invalid_argument("unsupported native melee sequence bounds, frequency or cycle");
        auto result = state;
        if (!result.mOffset)
            result.mOffset = initialMeleeSequenceOffset(animationClock);
        if (!result.mEaseStart)
        {
            result.mEaseStart = animationClock;
            result.mEaseEnd = checkedFloat(animationClock + result.mEaseEnd);
        }
        float clock = animationClock;
        if (result.mEasing)
        {
            // A completed state2 or5 changes to1 on this update, but doesn't
            // enter state1's separate previous-output assignment until next.
            if (clock >= result.mEaseEnd)
            {
                if (transitionFrame)
                {
                    result.mOffset = checkedFloat(*transitionFrame - clock);
                    transitionFrame.reset();
                }
                result.mEasing = false;
            }
            else if (clock < *result.mEaseStart)
                clock = *result.mEaseStart;
        }
        else
            result.mEaseStart = state.mOutputTime;
        const float input = transitionFrame ? *transitionFrame : checkedFloat(clock + *result.mOffset);
        const float delta = state.mLastInput ? checkedFloat(input - *state.mLastInput) : input;
        const float previous = state.mLastInput ? state.mWeightedTime : 0.f;
        const float weightedDelta = checkedFloat(frequency * delta);
        result.mWeightedTime = checkedFloat(weightedDelta + previous);
        result.mLastInput = input;
        float output = result.mWeightedTime;
        if (cycle == MeleeSequenceCycle::Loop)
        {
            const float span = checkedFloat(end - begin);
            if (span == 0) output = begin;
            else
            {
                const float relative = checkedFloat(output - begin);
                // Keep the first End sample. Wrap only subsequent cycles.
                if (relative == span) output = end;
                else
                {
                    output = checkedFloat(std::fmod(relative, span) + begin);
                    if (output < begin) output = checkedFloat(output + span);
                }
            }
        }
        result.mOutputTime = std::clamp(output, begin, end);
        return result;
    }

    NativeClampSequenceState advanceNativeResidentClampSequence(const NativeClampSequenceState& state,
        float previousAnimationClock, float animationClock, float frequency, float begin, float end,
        const std::array<float, 2>& keyTimes, float retirementDuration,
        bool freezeSlot, std::optional<float> transitionFrame)
    {
        for (float value : {previousAnimationClock, animationClock, frequency, begin, end}) finite(value);
        if (previousAnimationClock < 0 || animationClock < previousAnimationClock || frequency <= 0
            || end < begin || !std::isfinite(end - begin) || state.mInactive || state.mRetirement)
            throw std::invalid_argument("invalid native resident clamp frame");
        auto next = state;
        const float sentinel = -std::numeric_limits<float>::max();
        for (auto* field : {&next.mTiming.mOffset, &next.mTiming.mEaseStart, &next.mTiming.mLastInput})
            if (*field && **field == sentinel) field->reset();
        validateNativeClampSequenceState(next, transitionFrame, previousAnimationClock);
        if (!transitionFrame)
        {
            auto& timing = next.mTiming;
            const float input = previousAnimationClock + timing.mOffset.value_or(sentinel);
            const float delta = timing.mLastInput ? input - *timing.mLastInput : input;
            const float previous = timing.mLastInput ? timing.mWeightedTime : 0.f;
            const float weighted = frequency * delta + previous;
            timing.mOutputTime = std::clamp(weighted, begin, end);
            if (input == sentinel)
            {
                timing.mLastInput.reset();
                // The manager's first-input branch discards this weighted
                // value, even when the query temporarily stored infinity.
                // Preserve its clamped output for the state1 alias below.
                timing.mWeightedTime = 0;
            }
            else
            {
                finite(weighted);
                timing.mLastInput = input;
                timing.mWeightedTime = weighted;
            }
        }
        return advanceNativeClampSequence(next, animationClock, frequency, begin, end,
            keyTimes, retirementDuration, freezeSlot, transitionFrame);
    }

    MeleeSequenceTiming deactivateNativeSequenceTiming(const MeleeSequenceTiming& state, float frequency)
    {
        finite(frequency);
        if (frequency <= 0) throw std::invalid_argument("invalid native sequence deactivation frequency");
        for (float value : {state.mEaseEnd, state.mWeightedTime, state.mOutputTime}) finite(value);
        for (auto value : {state.mOffset, state.mEaseStart, state.mLastInput}) if (value) finite(*value);
        auto next = state;
        if (state.mLastInput)
        {
            const float sentinel = -std::numeric_limits<float>::max();
            const double quotient = double(state.mWeightedTime) / frequency;
            const float offset = checkedFloat(quotient - *state.mLastInput + state.mOffset.value_or(sentinel));
            if (offset == sentinel) next.mOffset.reset();
            else next.mOffset = offset;
        }
        return next;
    }

    template <class Frame, std::size_t Size, class Advance>
    static Frame advanceMeleeFrame(const Frame& frame,
        float duration, float speed, float frequency, float begin, float end,
        const std::array<float, Size>& keyTimes, bool freezeClock, Advance advancePhase,
        std::optional<float> transitionFrame)
    {
        nonnegative(duration);
        nonnegative(speed);
        // Owned pose capture stores its requested offset before the first
        // manager update anchors the ease interval and previous input.
        const bool freshCapture = transitionFrame && frame.mTiming.mEasing && frame.mTiming.mOffset
            && !frame.mTiming.mEaseStart && !frame.mTiming.mLastInput;
        if (speed == 0 || (!freshCapture
                && (frame.mTiming.mOffset.has_value() != frame.mTiming.mEaseStart.has_value()
                    || frame.mTiming.mOffset.has_value() != frame.mTiming.mLastInput.has_value())))
            throw std::invalid_argument("unsupported melee sequence initialization or speed");
        // Validate all keys/phase even while easing/frozen/uninitialized.
        (void)advancePhase(frame.mPhase, 0, 0, keyTimes);
        auto next = frame;
        next.mClock = advanceMeleeAnimationClock(frame.mClock, freezeClock ? 0.f : duration);
        if (!freezeClock && !frame.mTiming.mEasing && frame.mTiming.mOffset)
        {
            next.mTiming.mOffset = correctMeleeSequenceOffset(*frame.mTiming.mOffset, begin, speed, duration);
            next.mPhase = advancePhase(frame.mPhase, *next.mTiming.mOffset, next.mClock, keyTimes);
        }
        next.mTiming = updateMeleeSequenceTiming(next.mTiming, next.mClock, frequency, begin, end, transitionFrame);
        return next;
    }

    OrdinaryMeleeFrame advanceOrdinaryMeleeFrame(const OrdinaryMeleeFrame& frame,
        float duration, float speed, float frequency, float begin, float end,
        const std::array<float, 4>& keyTimes, bool freezeClock, std::optional<float> transitionFrame)
    {
        return advanceMeleeFrame(frame, duration, speed, frequency, begin, end, keyTimes, freezeClock,
            advanceOrdinaryMeleePhase, transitionFrame);
    }

    PowerMeleeFrame advancePowerMeleeFrame(const PowerMeleeFrame& frame,
        float duration, float speed, float frequency, float begin, float end,
        const std::array<float, 3>& keyTimes, bool freezeClock, std::optional<float> transitionFrame)
    {
        return advanceMeleeFrame(frame, duration, speed, frequency, begin, end, keyTimes, freezeClock,
            advancePowerMeleePhase, transitionFrame);
    }

    CounterMeleeFrame advanceCounterMeleeFrame(const CounterMeleeFrame& frame,
        float duration, float frequency, float begin, float end,
        const std::array<float, 3>& keyTimes, bool freezeClock, std::optional<float> transitionFrame,
        float retirementDuration)
    {
        nonnegative(duration);
        finite(retirementDuration);
        for (float value : {frequency, begin, end, frame.mTiming.mEaseEnd,
                 frame.mTiming.mWeightedTime, frame.mTiming.mOutputTime}) finite(value);
        if (frequency <= 0 || end < begin || !std::isfinite(end - begin))
            throw std::invalid_argument("invalid native counter sequence bounds");
        const bool capture = transitionFrame && frame.mTiming.mEasing && frame.mTiming.mOffset
            && !frame.mTiming.mEaseStart && !frame.mTiming.mLastInput;
        if (!capture && (frame.mTiming.mOffset.has_value() != frame.mTiming.mEaseStart.has_value()
                || frame.mTiming.mOffset.has_value() != frame.mTiming.mLastInput.has_value()))
            throw std::invalid_argument("partial native counter timing");
        for (const auto value : {frame.mTiming.mOffset, frame.mTiming.mEaseStart, frame.mTiming.mLastInput})
            if (value) finite(*value);
        if (frame.mRetirement && (!std::isfinite(frame.mRetirement->mDuration)
                || frame.mRetirement->mDuration <= 0 || frame.mPhase != PowerMeleePhase::End
                || !frame.mTiming.mOffset || frame.mTiming.mEasing || transitionFrame))
            throw std::invalid_argument("invalid native counter retirement");
        if (frame.mInactive && (frame.mPhase != PowerMeleePhase::End || !frame.mTiming.mOffset
                || frame.mTiming.mEasing || transitionFrame))
            throw std::invalid_argument("invalid native inactive counter");
        if ((frame.mPhase == PowerMeleePhase::End) != bool(frame.mRetirement || frame.mInactive))
            throw std::invalid_argument("incoherent native counter End ownership");
        if (frame.mRetirement && frame.mRetirement->mStartClock)
        {
            nonnegative(*frame.mRetirement->mStartClock);
            const float stop = checkedFloat(*frame.mRetirement->mStartClock + frame.mRetirement->mDuration);
            finite(stop);
            if (frame.mInactive && frame.mClock < stop)
                throw std::invalid_argument("premature native counter deactivation");
        }
        else if (frame.mRetirement && frame.mInactive)
            throw std::invalid_argument("unanchored inactive native counter");
        (void)advancePowerMeleePhase(frame.mPhase, 0, 0, keyTimes);
        auto next = frame;
        next.mClock = advanceMeleeAnimationClock(frame.mClock, freezeClock ? 0.f : duration);
        if (!next.mInactive && !next.mRetirement && !freezeClock
            && !frame.mTiming.mEasing && frame.mTiming.mOffset)
        {
            next.mPhase = advancePowerMeleePhase(frame.mPhase, *frame.mTiming.mOffset, next.mClock, keyTimes);
            // End detachment is independent of the one-step phase advance.
            if (checkedFloat(*frame.mTiming.mOffset + next.mClock) >= keyTimes.back())
            {
                next.mPhase = PowerMeleePhase::End;
                if (retirementDuration > 0) next.mRetirement = MeleeSequenceRetirement{retirementDuration, {}};
                else next.mInactive = true;
            }
        }
        if (next.mInactive) return next;
        if (next.mRetirement)
        {
            auto& span = *next.mRetirement;
            if (!std::isfinite(span.mDuration) || span.mDuration <= 0 || !next.mTiming.mOffset
                || next.mPhase != PowerMeleePhase::End || transitionFrame)
                throw std::invalid_argument("invalid native counter retirement");
            if (!span.mStartClock) span.mStartClock = next.mClock;
            finite(*span.mStartClock);
            const float stop = checkedFloat(*span.mStartClock + span.mDuration);
            finite(stop);
            if (next.mClock >= stop) { next.mInactive = true; return next; }
            auto manager = next.mTiming;
            manager.mEasing = true; manager.mEaseStart = span.mStartClock; manager.mEaseEnd = stop;
            next.mTiming = updateMeleeSequenceTiming(manager, next.mClock, frequency, begin, end);
            next.mTiming.mEasing = false;
        }
        else next.mTiming = updateMeleeSequenceTiming(next.mTiming, next.mClock, frequency, begin, end, transitionFrame);
        return next;
    }

    bool actorWaterProbe(float positionZ, float height, float ratio, float waterLevel)
    {
        finite(positionZ);
        finite(height);
        finite(ratio);
        finite(waterLevel);
        const float offset = checkedFloat(height * ratio);
        return double(waterLevel) > double(positionZ) + offset;
    }

    bool actorNeedsAir(bool pureAquatic, bool deeplySubmerged, bool swimming)
    {
        return pureAquatic ? !deeplySubmerged : deeplySubmerged && swimming;
    }

    void validateSwimBreathSettings(const SwimBreathSettings& settings)
    {
        finite(settings.mBase);
        finite(settings.mEnduranceMultiplier);
        finite(settings.mDamageMultiplier);
    }

    float swimBreathMaximum(std::int32_t endurance, const SwimBreathSettings& settings)
    {
        validateSwimBreathSettings(settings);
        return checkedFloat(double(endurance) * settings.mEnduranceMultiplier + settings.mBase);
    }

    float drowningDamage(std::int32_t baseHealth, float duration, const SwimBreathSettings& settings)
    {
        validateSwimBreathSettings(settings);
        nonnegative(duration);
        const float rate = checkedFloat(double(baseHealth) * settings.mDamageMultiplier);
        const float damage = checkedFloat(rate * duration);
        return damage > 0.f ? damage : 0.f;
    }

    SwimBreathUpdate updateSwimBreath(float remaining, float maximum, float duration,
        std::int32_t waterBreathing)
    {
        finite(remaining);
        finite(maximum);
        nonnegative(duration);
        const float updated = checkedFloat(remaining + (waterBreathing != 0 ? duration : -duration));
        if (updated < 0.f)
            return {0.f, true};
        return {std::min(updated, maximum), false};
    }

    bool requiresIncapacitation(float currentFatigue, bool paralyzed, bool essentialUnconscious)
    {
        finite(currentFatigue);
        return currentFatigue < 0 || paralyzed || essentialUnconscious;
    }

    namespace
    {
        // The original movement path can produce a transient NaN/Inf at zero
        // capacity. Its positive-cost test and expenditure cap consume these
        // before writing an actor value. Avoid an out-of-range float conversion.
        float movementRounded(double value)
        {
            if (std::isnan(value))
                return std::numeric_limits<float>::quiet_NaN();
            if (std::abs(value) > std::numeric_limits<float>::max())
                return std::copysign(std::numeric_limits<float>::infinity(), value);
            return static_cast<float>(value);
        }

        float movementEncumbrance(const MovementFatigueInput& input, const MovementFatigueSettings& settings)
        {
            finite(input.mCurrentFatigue);
            finite(input.mCurrentStrength);
            if (input.mCurrentEncumbrance < 0)
                throw std::invalid_argument("negative native inventory encumbrance");
            float capacity = movementRounded(double(input.mCurrentStrength) * settings.mStrengthCapacityMultiplier);
            // Native comparison preserves -0: unlike max(0, capacity), this
            // matters when positive weight divided by capacity becomes -Inf.
            if (capacity < 0)
                capacity = 0;
            if (capacity == 0)
                return input.mCurrentEncumbrance == 0 ? std::numeric_limits<float>::quiet_NaN()
                    : std::copysign(std::numeric_limits<float>::infinity(), capacity);
            return movementRounded(double(input.mCurrentEncumbrance) / capacity);
        }

        float movementDebit(float current, float cost)
        {
            // This comparison deliberately rejects an unordered (NaN) cost.
            return current > 0 && cost > 0 ? std::min(current, cost) : 0.f;
        }
    }

    void validateMovementFatigueSettings(const MovementFatigueSettings& settings)
    {
        for (float value : {settings.mStrengthCapacityMultiplier, settings.mRunBase, settings.mRunMultiplier,
                 settings.mJumpBase, settings.mJumpMultiplier, settings.mExpertJumpMultiplier})
            finite(value);
        for (float value : settings.mAthleticsMultipliers)
            finite(value);
    }

    float runningFatigueDebit(const MovementFatigueInput& input, float duration,
        const MovementFatigueSettings& settings, const CombatMasterySettings& mastery)
    {
        validateMovementFatigueSettings(settings);
        nonnegative(duration);
        const auto rank = combatMastery(input.mBaseSkill, mastery);
        const float ratio = movementEncumbrance(input, settings);
        const float rate = movementRounded(settings.mRunBase + double(ratio) * settings.mRunMultiplier);
        const float elapsedCost = movementRounded(rate * duration);
        const float cost = movementRounded(double(elapsedCost) * settings.mAthleticsMultipliers[static_cast<int>(rank)]);
        return movementDebit(input.mCurrentFatigue, cost);
    }

    float jumpingFatigueDebit(const MovementFatigueInput& input,
        const MovementFatigueSettings& settings, const CombatMasterySettings& mastery)
    {
        validateMovementFatigueSettings(settings);
        const auto rank = combatMastery(input.mBaseSkill, mastery);
        const float ratio = movementEncumbrance(input, settings);
        float cost = movementRounded(settings.mJumpBase + double(ratio) * settings.mJumpMultiplier);
        if (rank >= CombatMastery::Expert)
            cost = movementRounded(cost * settings.mExpertJumpMultiplier);
        return movementDebit(input.mCurrentFatigue, cost);
    }

    void validateFatigueRegenerationSettings(const FatigueRegenerationSettings& settings)
    {
        finite(settings.mBase);
        finite(settings.mEnduranceMultiplier);
    }

    float fatigueRegeneration(const FatigueRegenerationInput& input, const FatigueRegenerationSettings& settings)
    {
        validateFatigueRegenerationSettings(settings);
        const auto current = combatBaseValue(input.mCurrent);
        const auto base = combatBaseValue(input.mBase);
        finite(input.mMaximumModifier);
        nonnegative(input.mDuration);
        if (double(current) >= double(base) + input.mMaximumModifier)
            return 0;
        const float rate = checkedFloat(settings.mBase + double(input.mEndurance) * settings.mEnduranceMultiplier);
        return std::max(0.f, checkedFloat(rate * input.mDuration));
    }

    float healthRestoration(float current, std::int32_t base, float maximumModifier)
    {
        finite(current);
        finite(maximumModifier);
        const float maximum = checkedFloat(double(base) + maximumModifier);
        return maximum > current ? checkedFloat(maximum - current) : 0.f;
    }

    void validateMagickaRegenerationSettings(const MagickaRegenerationSettings& settings)
    {
        finite(settings.mBase);
        finite(settings.mWillpowerMultiplier);
    }

    float magickaRegeneration(const MagickaRegenerationInput& input, const MagickaRegenerationSettings& settings)
    {
        validateMagickaRegenerationSettings(settings);
        const auto current = combatBaseValue(input.mCurrent);
        finite(input.mMaximumModifier);
        nonnegative(input.mDuration);
        const float maximum = checkedFloat(double(input.mBase) + input.mMaximumModifier);
        if ((input.mCheckActiveMagicItem && input.mHasActiveMagicItem)
            || input.mStuntedMagicka > 0 || maximum <= static_cast<float>(current))
            return 0;
        const float rate = checkedFloat((settings.mBase + double(input.mWillpower) * settings.mWillpowerMultiplier)
            * (double(maximum) / FullPercent));
        return std::max(0.f, checkedFloat(rate * input.mDuration));
    }

    CombatConeResult combatHitCone(float facingRadians, float bearingRadians, float coneDegrees)
    {
        finite(facingRadians);
        finite(bearingRadians);
        nonnegative(coneDegrees);
        const float difference = std::abs(checkedFloat(facingRadians - bearingRadians));
        // Original conversion constant, not an independently recomputed 180/pi.
        float degrees = checkedFloat(double(difference) * 57.2957763671875);
        if (degrees > 180)
            degrees = std::abs(checkedFloat(double(degrees) - 360));
        return {degrees, coneDegrees > degrees};
    }

    std::optional<std::size_t> selectMeleeContact(std::span<const MeleeContactCandidate> candidates,
        float reach, std::optional<std::size_t> selectedTarget)
    {
        nonnegative(reach);
        if (selectedTarget && *selectedTarget >= candidates.size())
            throw std::invalid_argument("native selected melee target outside candidate inventory");
        const auto valid = [&](const MeleeContactCandidate& candidate, bool selected) {
            if (!selected && !candidate.mEligible)
                return false;
            finite(candidate.mDistance); // Overlapping hulls can have negative distance.
            nonnegative(candidate.mFacingDegrees);
            return candidate.mInsideCone && candidate.mDistance <= reach;
        };
        if (selectedTarget)
            return valid(candidates[*selectedTarget], true) ? selectedTarget : std::nullopt;
        std::optional<std::size_t> result;
        for (std::size_t i = 0; i < candidates.size(); ++i)
            if (valid(candidates[i], false)
                && (!result || candidates[i].mFacingDegrees <= candidates[*result].mFacingDegrees))
                result = i;
        return result;
    }

    void validateMeleeReachSettings(const MeleeReachSettings& settings)
    {
        nonnegative(settings.mCombatDistance);
        nonnegative(settings.mHandMultiplier);
        nonnegative(settings.mGiantMultiplier);
    }

    float weaponMeleeReach(float weaponReach, float scale, const MeleeReachSettings& settings)
    {
        validateMeleeReachSettings(settings);
        nonnegative(weaponReach);
        nonnegative(scale);
        return checkedFloat(settings.mCombatDistance * weaponReach * scale);
    }

    float unarmedMeleeReach(float scale, const MeleeReachSettings& settings)
    {
        return weaponMeleeReach(settings.mHandMultiplier, scale, settings);
    }

    float creatureMeleeReach(std::uint8_t reach, std::uint8_t creatureType, float scale,
        const MeleeReachSettings& settings)
    {
        validateMeleeReachSettings(settings);
        nonnegative(scale);
        constexpr unsigned giantCreature = 5;
        if (creatureType > giantCreature)
            throw std::invalid_argument("invalid native creature reach type");
        const float base = creatureType == giantCreature ? checkedFloat(double(reach) * settings.mGiantMultiplier) : reach;
        return checkedFloat(double(base) * scale);
    }

    float meleeContactDistance(float referenceDistance, const MeleeDistanceActor& attacker,
        const MeleeDistanceActor& target, bool selectedTarget, float slopeDifference)
    {
        nonnegative(referenceDistance);
        nonnegative(slopeDifference);
        for (const auto* actor : {&attacker, &target})
        {
            for (float coordinate : actor->mPosition)
                finite(coordinate);
            finite(actor->mMinimumZ);
            finite(actor->mMaximumZ);
            nonnegative(actor->mMaximumY);
            nonnegative(actor->mScale);
            if (actor->mMinimumZ > actor->mMaximumZ)
                throw std::invalid_argument("inverted native melee bounds");
        }
        // Native invalid/cross-space distance sentinel bypasses bounds entirely.
        if (referenceDistance == std::numeric_limits<float>::max())
            return referenceDistance;
        float distance = referenceDistance;
        if (attacker.mIsActor && target.mIsActor)
        {
            const float dz = checkedFloat(attacker.mPosition[2] - target.mPosition[2]);
            if ((attacker.mSwimming && target.mSwimming)
                || (selectedTarget && std::abs(dz) >= slopeDifference))
            {
                const float aMin = checkedFloat(attacker.mMinimumZ + attacker.mPosition[2]);
                const float aMax = checkedFloat(attacker.mMaximumZ + attacker.mPosition[2]);
                const float tMin = checkedFloat(target.mMinimumZ + target.mPosition[2]);
                const float tMax = checkedFloat(target.mMaximumZ + target.mPosition[2]);
                if (aMax >= tMin && tMax >= aMin)
                {
                    const float dx = checkedFloat(attacker.mPosition[0] - target.mPosition[0]);
                    const float dy = checkedFloat(attacker.mPosition[1] - target.mPosition[1]);
                    const float squared = checkedFloat(double(dx) * dx + double(dy) * dy);
                    distance = std::sqrt(squared);
                }
            }
        }
        // The original stores each product as double and truncates the sum
        // once. Subtracting two float half-extents gives different boundaries.
        const double radius = double(attacker.mMaximumY) * attacker.mScale
            + double(target.mMaximumY) * target.mScale;
        if (!std::isfinite(radius) || radius >= 2147483648.0)
            throw std::invalid_argument("native melee radius outside supported int32 domain");
        return checkedFloat(double(distance) - static_cast<std::int32_t>(radius));
    }

    void validateEssentialRecoverySettings(const EssentialRecoverySettings& settings)
    {
        nonnegative(settings.mDelay);
        nonnegative(settings.mHealthFraction);
    }

    bool nativeHealthCallbackEligible(std::uint32_t rawLifeState, float currentHealth)
    {
        finite(currentHealth);
        return !NativeLife::skipHealthCallback(rawLifeState) && currentHealth < 1;
    }

    NativeDeathDecision nativeDeathDecision(const NativeDeathInput& input)
    {
        if (NativeLife::skipHealthCallback(input.mRawLifeState))
            return NativeDeathDecision::Skip;
        if (!input.mEssentialHandlingEnabled || !input.mBaseEssential)
            return NativeDeathDecision::Die;
        if (input.mRawLifeState == NativeLife::RefreshWithoutWitness
            || input.mRawLifeState == NativeLife::RefreshWithWitness)
            return NativeDeathDecision::RefreshEssentialHealth;
        return NativeDeathDecision::EnterEssentialUnconscious;
    }

    EssentialRecoveryHealth essentialRecoveryHealth(std::int32_t baseHealth, float currentHealth,
        const EssentialRecoverySettings& settings)
    {
        validateEssentialRecoverySettings(settings);
        finite(currentHealth);
        const float target = checkedFloat(static_cast<float>(baseHealth) * settings.mHealthFraction);
        return {target, checkedFloat(target - currentHealth)};
    }

    EssentialRecoveryTick advanceEssentialRecovery(float remaining, float frameSeconds,
        bool essentialUnconscious, std::int8_t knockedState)
    {
        finite(remaining);
        nonnegative(frameSeconds);
        if (!essentialUnconscious
            || (knockedState != ESM4::Knocked::HitDown && knockedState != ESM4::Knocked::Incapacitated))
            return {remaining, false};
        const float next = checkedFloat(remaining - frameSeconds);
        return {next, next <= 0.f};
    }

    std::int32_t creatureNaturalDamage(std::uint16_t baseDamage, float fatigueRatio,
        const PhysicalCombatSettings& settings)
    {
        validatePhysicalCombatSettings(settings);
        const float damage = checkedFloat(double(baseDamage) * fatigueValue(fatigueRatio, settings));
        if (double(damage) < std::numeric_limits<std::int32_t>::min()
            || double(damage) > std::numeric_limits<std::int32_t>::max())
            throw std::invalid_argument("native creature damage integer overflow");
        return static_cast<std::int32_t>(damage);
    }

    float masteryPhysicalKnockdownForce(const MasteryKnockdownForceSettings& settings)
    {
        finite(settings.mMinimumForce); finite(settings.mMaximumForce);
        finite(settings.mMinimumDamage); finite(settings.mMaximumDamage);
        if (settings.mMaximumDamage <= settings.mMinimumDamage)
            throw std::invalid_argument("invalid mastery physical force damage interval");
        const double fraction = std::clamp((50.0 - settings.mMinimumDamage)
            / (double(settings.mMaximumDamage) - settings.mMinimumDamage), 0.0, 1.0);
        return checkedFloat(settings.mMinimumForce
            + (double(settings.mMaximumForce) - settings.mMinimumForce) * fraction);
    }

    PhysicalHitRecoveryAction resolvePhysicalHitRecovery(const PhysicalHitRecoveryInput& input)
    {
        finite(input.mStartedHour); finite(input.mCurrentHour);
        nonnegative(input.mTimeScale); finite(input.mCurrentFatigue);
        if (input.mCurrentFatigue < 0 || input.mParalyzed)
            return PhysicalHitRecoveryAction::Wait;
        // Retain the original reversed-clock branch as observed. It is not
        // ordinary modulo24 subtraction; no unrelated calendar fix belongs here.
        constexpr int reversedClockOffset = 23;
        constexpr float rootCheckHours = .00066f;
        constexpr float forcedGetUpHours = .0015f;
        const float elapsed = input.mStartedHour > input.mCurrentHour
            ? checkedFloat(double(input.mStartedHour) + reversedClockOffset - input.mCurrentHour)
            : checkedFloat(input.mCurrentHour - input.mStartedHour);
        if (elapsed <= double(input.mTimeScale) * rootCheckHours)
            return PhysicalHitRecoveryAction::Wait;
        if (elapsed > double(input.mTimeScale) * forcedGetUpHours)
            return PhysicalHitRecoveryAction::GetUp;
        return PhysicalHitRecoveryAction::CheckRootHeight;
    }

    bool physicalHitRootHeightReady(std::optional<float> relativeRootHeight)
    {
        if (!relativeRootHeight) return true;
        finite(*relativeRootHeight);
        constexpr float maxGetUpRootHeight = 16.f;
        return *relativeRootHeight <= maxGetUpRootHeight;
    }

    PhysicalReactionInitialization resolvePhysicalReactionInitialization(
        std::uint32_t rawLifeState, std::int8_t knockedState, float currentFatigue,
        std::int32_t paralysisInteger, bool duplicatePlayerAnimation)
    {
        using Action = PhysicalReactionInitializationAction;
        // Native Player view duplication returns before life/stat queries.
        if (duplicatePlayerAnimation)
            return {knockedState, false, Action::SkipDuplicatePlayerAnimation};
        if (NativeLife::deadOrDying(rawLifeState))
            return {0, false, Action::ClearActorLifeReaction};
        // Only a fresh process starts a new reaction.
        if (!requiresIncapacitation(
                currentFatigue, paralysisInteger != 0, rawLifeState == NativeLife::EssentialUnconscious))
            return {knockedState, false, Action::DispatchExistingState};
        if (knockedState == ESM4::Knocked::Upright)
            return paralysisInteger != 0
                ? PhysicalReactionInitialization{ESM4::Knocked::Incapacitated, false, Action::BeginParalysis}
                : PhysicalReactionInitialization{ESM4::Knocked::FatigueEntry, false, Action::BeginFatigue};
        return { knockedState, knockedState == ESM4::Knocked::HitDown || knockedState == ESM4::Knocked::HitEntry,
            Action::DispatchExistingState };
    }

    bool knockdownBlendEntryReady(bool hasRoot, std::optional<float> hierarchyGain)
    {
        return !hasRoot || hierarchyGain.value_or(1.f) <= 0.f;
    }

    void validateKnockdownSettings(const KnockdownSettings& settings)
    {
        for (float value : {settings.mAgilityBase, settings.mAgilityMultiplier,
                 settings.mDamageBase, settings.mDamageMultiplier, settings.mMaximumChance})
            finite(value);
        if (settings.mMaximumChance < 0 || settings.mMaximumChance > 1)
            throw std::invalid_argument("invalid native knockdown chance");
    }

    void validateKnockbackSettings(const KnockbackSettings& settings)
    {
        for (float value : {settings.mAgilityBase, settings.mAgilityMultiplier,
                 settings.mDamageBase, settings.mDamageMultiplier})
            finite(value);
        nonnegative(settings.mMaximumForce);
        nonnegative(settings.mDuration);
    }

    float damageKnockback(std::int32_t agility, std::int32_t luck, float fatigueRatio,
        std::int32_t damage, const KnockbackSettings& settings, const PhysicalCombatSettings& physical)
    {
        validateKnockbackSettings(settings);
        validatePhysicalCombatSettings(physical);
        const float fatigue = fatigueValue(fatigueRatio, physical);
        if (fatigue == 0)
            throw std::invalid_argument("singular native knockback fatigue factor");
        const float adjusted = checkedFloat(double(skillValue(agility, luck, physical)) / fatigue);
        const float damageFactor = checkedFloat(double(damage) * settings.mDamageMultiplier + settings.mDamageBase);
        const float agilityFactor = checkedFloat(double(settings.mAgilityMultiplier) * adjusted + settings.mAgilityBase);
        return std::min(checkedFloat(damageFactor * agilityFactor), settings.mMaximumForce);
    }

    std::int32_t combatBaseValue(float value)
    {
        finite(value);
        const double result = std::floor(double(value));
        if (result < std::numeric_limits<std::int32_t>::min() || result > std::numeric_limits<std::int32_t>::max())
            throw std::invalid_argument("native combat base value integer overflow");
        return static_cast<std::int32_t>(result);
    }

    float combatFatigueRatio(float current, std::int32_t base)
    {
        finite(current);
        return base == 0 ? 1.f : checkedFloat(double(current) / static_cast<float>(base));
    }

    void validateBlockCostSettings(const BlockCostSettings& settings)
    {
        for (float value : {settings.mBase, settings.mMultiplier, settings.mSkillBase, settings.mSkillMultiplier})
            finite(value);
    }

    BlockContactCosts blockContactCosts(std::int32_t baseBlock, std::int32_t currentBlock,
        float damage, float absorbedFraction, bool hasBlockingItem,
        const BlockCostSettings& settings, const CombatMasterySettings& mastery)
    {
        validateBlockCostSettings(settings);
        nonnegative(damage);
        nonnegative(absorbedFraction);
        if (absorbedFraction > 1)
            throw std::invalid_argument("invalid native block absorbed fraction");
        const auto rank = combatMastery(baseBlock, mastery);
        BlockContactCosts result{};
        if (rank == CombatMastery::Novice)
        {
            const float skill = checkedFloat(double(currentBlock) * settings.mSkillMultiplier + settings.mSkillBase);
            const float block = checkedFloat(double(settings.mMultiplier) * absorbedFraction + settings.mBase);
            result.mFatigueDebit = checkedFloat(double(skill) + block);
        }
        if (rank <= CombatMastery::Apprentice && hasBlockingItem)
            result.mBlockingItemWear = checkedFloat(double(damage) * absorbedFraction);
        return result;
    }

    float blockedHealthDamage(float damage, float absorbedFraction)
    {
        nonnegative(damage);
        nonnegative(absorbedFraction);
        if (absorbedFraction > 1)
            throw std::invalid_argument("invalid native block absorbed fraction");
        if (absorbedFraction == 0)
            return damage;
        return checkedFloat(damage * (1.f - absorbedFraction));
    }

    float blockedArmorWear(float wear, float absorbedFraction, bool unarmedBlock)
    {
        nonnegative(wear);
        nonnegative(absorbedFraction);
        if (absorbedFraction > 1)
            throw std::invalid_argument("invalid native block absorbed fraction");
        if (unarmedBlock)
            return wear;
        const float remainder = checkedFloat(double(wear) * (1.0 - absorbedFraction));
        const float result = std::max(0.f, checkedFloat(wear - remainder));
        return absorbedFraction >= 1 ? 0.f : result;
    }

    bool damageKnockdown(std::int32_t agility, std::int32_t luck, float fatigueRatio,
        std::int32_t damage, unsigned draw, const KnockdownSettings& settings,
        const PhysicalCombatSettings& physical)
    {
        validateKnockdownSettings(settings);
        validatePhysicalCombatSettings(physical);
        if (!ESM4::RandomDraw::validPercentile(draw))
            throw std::invalid_argument("invalid native knockdown percentile");
        const float adjusted = checkedFloat(double(skillValue(agility, luck, physical)) * fatigueValue(fatigueRatio, physical));
        const float numerator = checkedFloat(double(damage) * settings.mDamageMultiplier + settings.mDamageBase);
        const float denominator = checkedFloat(double(settings.mAgilityMultiplier) * adjusted + settings.mAgilityBase);
        float threshold = settings.mMaximumChance;
        if (denominator == 0)
        {
            // Original unordered 0/0 comparison fails; positive infinity is
            // capped, negative infinity cannot beat any nonnegative draw.
            if (numerator == 0 || std::signbit(numerator) != std::signbit(denominator))
                return false;
        }
        else
        {
            const double ratio = double(numerator) / denominator;
            if (ratio < -std::numeric_limits<float>::max())
                return false;
            if (ratio <= std::numeric_limits<float>::max())
                threshold = std::min(checkedFloat(ratio), settings.mMaximumChance);
        }
        // Original divides the integer remainder by double 100 and uses <=.
        return double(draw) / ESM4::RandomDraw::PercentileCount <= threshold;
    }

    CombatRandomDraw combatRandomDraw(std::uint32_t state) noexcept
    {
        const std::uint32_t next = state * crtMultiplier + crtIncrement;
        return {next, static_cast<std::uint16_t>((next >> 16) & RandomDraw::RawMaximum)};
    }

    std::uint32_t combatRandomDistance(std::uint32_t begin, std::uint32_t end) noexcept
    {
        // The native CRT multiplier is1 mod4 and its increment is odd. Each
        // 2^bit-step affine map therefore flips bit while preserving all
        // lower bits. Lift the unique distance one bit at a time.
        std::uint32_t multiplier = crtMultiplier, increment = crtIncrement, distance = 0, mask = 1;
        for (unsigned bit = 0; bit < 32; ++bit, mask <<= 1)
        {
            if ((begin ^ end) & mask)
            {
                begin = begin * multiplier + increment;
                distance |= mask;
            }
            increment *= multiplier + 1;
            multiplier *= multiplier;
        }
        return distance;
    }

    NativeSequenceSelection selectNativeSequenceVariant(NativeSequenceCollection collection,
        std::uint32_t count, std::uint8_t requested, std::uint32_t randomState)
    {
        if (count == 0 || count > std::numeric_limits<std::int32_t>::max())
            throw std::invalid_argument("unsupported native sequence collection size");
        if (collection == NativeSequenceCollection::Single)
        {
            if (count != 1)
                throw std::invalid_argument("native single sequence collection requires one item");
            return {0, randomState, 0};
        }
        if (collection != NativeSequenceCollection::Multiple)
            throw std::invalid_argument("invalid native sequence collection kind");
        if (requested <= std::numeric_limits<std::int8_t>::max() && requested < count)
            return {requested, randomState, 0};
        const auto draw = combatRandomDraw(randomState);
        return {draw.mValue % count, draw.mNextState, 1};
    }

    NativePlayerReactionSelection selectNativePlayerReactionResources(bool firstPersonCamera,
        const NativeSequenceResources& body, const NativeSequenceResources& firstPerson,
        std::uint32_t randomState)
    {
        const auto validate = [](const NativeSequenceResources& resources) {
            if (resources.mPaths.empty() || resources.mPaths.size() > std::numeric_limits<std::int32_t>::max())
                throw std::invalid_argument("invalid Player reaction resource count");
            // An explicit index validates collection identity without drawing.
            selectNativeSequenceVariant(resources.mCollection, static_cast<std::uint32_t>(resources.mPaths.size()), 0, 0);
            for (const auto path : resources.mPaths)
                if (path.empty() || path.find('\0') != std::string_view::npos || path.ends_with('\\'))
                    throw std::invalid_argument("invalid Player reaction resource path");
        };
        validate(body);
        validate(firstPerson);
        const auto select = [](const NativeSequenceResources& resources, std::uint32_t state) {
            return selectNativeSequenceVariant(resources.mCollection,
                static_cast<std::uint32_t>(resources.mPaths.size()), SequenceGroup::Missing, state);
        };
        const auto preflight = select(firstPersonCamera ? firstPerson : body, randomState);
        const auto playback = select(body, preflight.mNextState);
        const auto basename = [](std::string_view path) {
            const auto separator = path.rfind('\\');
            return separator == std::string_view::npos ? path : path.substr(separator + 1);
        };
        if (firstPerson.mCollection == NativeSequenceCollection::Multiple)
        {
            const auto name = basename(body.mPaths[playback.mIndex]);
            for (std::size_t i = 0; i < firstPerson.mPaths.size(); ++i)
                if (basename(firstPerson.mPaths[i]) == name)
                    return {preflight.mIndex, playback.mIndex, static_cast<std::uint32_t>(i), true,
                        playback.mNextState, preflight.mDraws + playback.mDraws};
        }
        const auto fallback = select(firstPerson, playback.mNextState);
        return {preflight.mIndex, playback.mIndex, fallback.mIndex, false,
            fallback.mNextState, preflight.mDraws + playback.mDraws + fallback.mDraws};
    }

    void validateArmorWearSelectionSettings(const ArmorWearSelectionSettings& settings)
    {
        for (int value : {settings.mHeadChance, settings.mUpperBodyChance, settings.mLowerBodyChance,
                 settings.mHandsChance, settings.mFeetChance})
            if (value < 0 || value > FullPercent)
                throw std::invalid_argument("invalid native armor wear selection percentage");
    }

    std::optional<ArmorWearSlot> selectArmorWearSlot(unsigned draw,
        const std::array<bool, ESM4::ArmorWearCount>& available, const ArmorWearSelectionSettings& settings)
    {
        validateArmorWearSelectionSettings(settings);
        if (!ESM4::RandomDraw::validPercentile(draw))
            throw std::invalid_argument("invalid native armor wear selection draw");
        const auto has = [&](ArmorWearSlot slot) { return available[static_cast<unsigned>(slot)]; };
        unsigned threshold = settings.mHeadChance;
        if (draw < threshold)
        {
            if (has(ArmorWearSlot::Head))
                return ArmorWearSlot::Head;
            if (has(ArmorWearSlot::Hair))
                return ArmorWearSlot::Hair;
        }
        for (const auto& [chance, slot] : {std::pair{settings.mUpperBodyChance, ArmorWearSlot::UpperBody},
                 {settings.mLowerBodyChance, ArmorWearSlot::LowerBody}, {settings.mHandsChance, ArmorWearSlot::Hands}})
        {
            threshold += chance;
            if (draw < threshold && has(slot))
                return slot;
        }
        threshold += settings.mFeetChance;
        if (draw < threshold)
            return has(ArmorWearSlot::Feet) ? std::optional{ArmorWearSlot::Feet} : std::nullopt;
        return has(ArmorWearSlot::Shield) ? std::optional{ArmorWearSlot::Shield} : std::nullopt;
    }

    ArmorWearSelection selectArmorWear(std::uint32_t state,
        const std::array<bool, ESM4::ArmorWearCount>& available, const ArmorWearSelectionSettings& settings)
    {
        validateArmorWearSelectionSettings(settings);
        for (unsigned attempt = 1; attempt <= ArmorWearSelectionAttempts; ++attempt)
        {
            const auto draw = combatRandomDraw(state);
            state = draw.mNextState;
            if (const auto slot
                = selectArmorWearSlot(draw.mValue % ESM4::RandomDraw::PercentileCount, available, settings))
                return {slot, state, attempt};
        }
        return {std::nullopt, state, ArmorWearSelectionAttempts};
    }

    void validateArmorWearMasterySettings(const ArmorWearMasterySettings& settings)
    {
        for (float value : {settings.mLightNoviceMultiplier, settings.mHeavyNoviceMultiplier,
                 settings.mLightJourneymanMultiplier, settings.mHeavyJourneymanMultiplier})
            nonnegative(value);
    }

    float armorWearMasteryMultiplier(std::int32_t skill, ArmorWeight weight,
        const ArmorWearMasterySettings& settings, const CombatMasterySettings& mastery)
    {
        validateArmorWearMasterySettings(settings);
        const auto rank = combatMastery(skill, mastery);
        switch (weight)
        {
            case ArmorWeight::Light:
                return rank >= CombatMastery::Journeyman ? settings.mLightJourneymanMultiplier
                    : rank == CombatMastery::Novice ? settings.mLightNoviceMultiplier : 1.f;
            case ArmorWeight::Heavy:
                return rank >= CombatMastery::Journeyman ? settings.mHeavyJourneymanMultiplier
                    : rank == CombatMastery::Novice ? settings.mHeavyNoviceMultiplier : 1.f;
        }
        throw std::invalid_argument("invalid native armor weight class");
    }

    float conditionAfterWear(float current, float wear)
    {
        nonnegative(current);
        finite(wear);
        if (wear <= 0.f)
            return current;
        const float remaining = checkedFloat(double(current) - wear);
        return remaining < 1.f ? 0.f : remaining;
    }

    std::optional<float> nativeConditionAfterWear(double current, float wear)
    {
        finite(wear);
        if (!std::isfinite(current) || current < 0)
            throw std::invalid_argument("invalid native condition reader result");
        if (wear <= 0)
            return std::nullopt;
        const float remaining = checkedFloat(current - double(wear));
        return remaining < 1.f ? 0.f : remaining;
    }

    std::optional<float> nativeArmorConditionAfterWear(double current, float wear,
        std::int32_t baseSkill, ArmorWeight weight, const ArmorWearMasterySettings& settings,
        const CombatMasterySettings& mastery, bool bypassMastery)
    {
        finite(wear);
        if (!std::isfinite(current) || current < 0)
            throw std::invalid_argument("invalid native armor condition reader result");
        validateArmorWearMasterySettings(settings);
        validateCombatMasterySettings(mastery);
        if (weight != ArmorWeight::Light && weight != ArmorWeight::Heavy)
            throw std::invalid_argument("invalid native armor weight class");
        if (wear <= 0)
            return std::nullopt;
        const float multiplier = bypassMastery ? 1.f
            : armorWearMasteryMultiplier(baseSkill, weight, settings, mastery);
        const float adjusted = checkedFloat(wear * multiplier);
        const float remaining = checkedFloat(current - double(adjusted));
        return remaining < 1.f ? 0.f : remaining;
    }

    NormalWeaponResistance resistNormalWeapon(float damage, std::int32_t resistance, bool bypass)
    {
        nonnegative(damage);
        if (bypass || resistance <= 0)
            return {damage, false};
        if (resistance >= FullPercent)
            return {0, true};
        return {checkedFloat(double(damage) * (1.0 - double(resistance) / FullPercent)), false};
    }

    ArmorMitigation mitigateArmor(float damage, float rating, float maximumFraction, bool bypass)
    {
        nonnegative(damage);
        finite(rating);
        nonnegative(maximumFraction);
        const float fraction = bypass
            ? 0.f
            : std::min(checkedFloat(std::min(double(rating), double(FullPercent)) / FullPercent), maximumFraction);
        return {checkedFloat(double(damage) * (1.0 - fraction)), fraction};
    }

    void validateDurabilitySettings(const DurabilitySettings& settings)
    {
        nonnegative(settings.mWeaponDamageMultiplier);
        nonnegative(settings.mArmorDamageMultiplier);
    }

    float weaponWear(std::uint16_t baseDamage, const DurabilitySettings& settings)
    {
        validateDurabilitySettings(settings);
        return checkedFloat(double(baseDamage) * settings.mWeaponDamageMultiplier);
    }

    float armorWear(float incomingDamage, float absorbedFraction, const DurabilitySettings& settings)
    {
        validateDurabilitySettings(settings);
        nonnegative(incomingDamage);
        finite(absorbedFraction);
        if (absorbedFraction > 1.f)
            throw std::invalid_argument("invalid native absorbed damage fraction");
        return checkedFloat(double(incomingDamage) * absorbedFraction * settings.mArmorDamageMultiplier);
    }

    void validateCombatMasterySettings(const CombatMasterySettings& settings)
    {
        if (settings.mMinimumSkill.front() < 0
            || !std::is_sorted(settings.mMinimumSkill.begin(), settings.mMinimumSkill.end()))
            throw std::invalid_argument("invalid native combat mastery thresholds");
    }
    void validatePowerAttackSettings(const PowerAttackSettings& settings)
    {
        for (const float value : {settings.mBaseMultiplier, settings.mStandingMultiplier,
                 settings.mSideMultiplier, settings.mBackwardMultiplier, settings.mForwardMultiplier})
            nonnegative(value);
    }
    CombatMastery combatMastery(std::int32_t skill, const CombatMasterySettings& settings)
    {
        validateCombatMasterySettings(settings);
        return static_cast<CombatMastery>(std::upper_bound(settings.mMinimumSkill.begin(),
            settings.mMinimumSkill.end(), skill) - settings.mMinimumSkill.begin());
    }
    void validateMeleeInputSettings(const MeleeInputSettings& settings)
    {
        if (!std::isfinite(settings.mPowerAttackDelay) || !std::isfinite(settings.mPowerAttackSpeechChance))
            throw std::invalid_argument("invalid native power attack input setting");
        validateCombatMasterySettings(settings.mMastery);
    }
    bool powerAttackSpeechRoll(unsigned rawDraw, float chance)
    {
        if (!ESM4::RandomDraw::validRaw(rawDraw) || !std::isfinite(chance))
            throw std::invalid_argument("invalid native power attack speech roll");
        // Preserve equality at both endpoints. Native compares directly with
        // the finite signed setting; it does not clamp it to a probability.
        return ESM4::RandomDraw::rawFraction(rawDraw) <= chance;
    }
    bool airborneMeleeStartAllowed(std::int32_t baseAcrobatics, bool airborne,
        const MeleeInputSettings& settings)
    {
        validateMeleeInputSettings(settings);
        return combatMastery(baseAcrobatics, settings.mMastery) > CombatMastery::Novice || !airborne;
    }
    bool heldPowerAttackAllowed(std::int32_t baseAcrobatics, bool swimming, bool airborne,
        const MeleeInputSettings& settings)
    {
        validateMeleeInputSettings(settings);
        return !swimming && (combatMastery(baseAcrobatics, settings.mMastery) > CombatMastery::Apprentice
            || !airborne);
    }
    std::optional<PowerAttackDirection> sidePowerAttackDirection(std::int32_t baseSkill,
        float strafe, float forward, const CombatMasterySettings& mastery)
    {
        if (!std::isfinite(strafe) || !std::isfinite(forward))
            throw std::invalid_argument("invalid power attack movement");
        if (combatMastery(baseSkill, mastery) < CombatMastery::Journeyman
            || strafe == 0 || forward != 0)
            return std::nullopt;
        return strafe < 0 ? PowerAttackDirection::Left : PowerAttackDirection::Right;
    }
    std::optional<PowerAttackDirection> longitudinalPowerAttackDirection(std::int32_t baseSkill,
        float strafe, float forward, const CombatMasterySettings& mastery)
    {
        finite(strafe); finite(forward);
        const auto rank = combatMastery(baseSkill, mastery);
        if (strafe != 0) return std::nullopt;
        if (forward < 0 && rank >= CombatMastery::Expert) return PowerAttackDirection::Backward;
        if (forward > 0 && rank >= CombatMastery::Master) return PowerAttackDirection::Forward;
        return std::nullopt;
    }

    float powerAttackMultiplier(std::int32_t skill, PowerAttackDirection direction,
        const PowerAttackSettings& settings, const CombatMasterySettings& mastery)
    {
        validatePowerAttackSettings(settings);
        const auto rank = combatMastery(skill, mastery);
        switch (direction)
        {
            case PowerAttackDirection::Standing:
                return rank >= CombatMastery::Apprentice ? settings.mStandingMultiplier : settings.mBaseMultiplier;
            case PowerAttackDirection::Left:
            case PowerAttackDirection::Right:
                return rank >= CombatMastery::Journeyman ? settings.mSideMultiplier : settings.mBaseMultiplier;
            case PowerAttackDirection::Backward:
                return rank >= CombatMastery::Expert ? settings.mBackwardMultiplier : settings.mBaseMultiplier;
            case PowerAttackDirection::Forward:
                return rank >= CombatMastery::Master ? settings.mForwardMultiplier : settings.mBaseMultiplier;
        }
        throw std::invalid_argument("invalid native power attack direction");
    }

    void validatePhysicalCombatSettings(const PhysicalCombatSettings& settings)
    {
        for (const float value : { settings.mLuckSkillMultiplier, settings.mFatigueBase,
                 settings.mFatigueMultiplier, settings.mWeaponMultiplier, settings.mSkillBase,
                 settings.mSkillMultiplier, settings.mConditionBase, settings.mConditionMultiplier,
                 settings.mAttributeBase, settings.mAttributeMultiplier })
            nonnegative(value);
    }

    void validateAttackFatigueSettings(const AttackFatigueSettings& settings)
    {
        nonnegative(settings.mBase);
        nonnegative(settings.mWeightMultiplier);
        nonnegative(settings.mPowerMultiplier);
    }

    float attackFatigueCost(float weaponWeight, bool powerAttack, const AttackFatigueSettings& settings)
    {
        validateAttackFatigueSettings(settings);
        nonnegative(weaponWeight);
        const float cost = checkedFloat(settings.mBase + double(weaponWeight) * settings.mWeightMultiplier);
        return powerAttack ? checkedFloat(cost * settings.mPowerMultiplier) : cost;
    }

    float effectiveCombatSkill(std::int32_t skill, std::int32_t luck, const PhysicalCombatSettings& settings)
    {
        validatePhysicalCombatSettings(settings);
        return skillValue(skill, luck, settings);
    }

    float combatFatigueMultiplier(float ratio, const PhysicalCombatSettings& settings)
    {
        validatePhysicalCombatSettings(settings);
        return fatigueValue(ratio, settings);
    }

    float weaponDamage(const WeaponDamageInput& input, const PhysicalCombatSettings& settings)
    {
        validatePhysicalCombatSettings(settings);
        nonnegative(input.mConditionRatio);
        finite(input.mFatigueRatio);
        nonnegative(input.mAttackMultiplier);
        if (input.mAttribute < 0)
            throw std::invalid_argument("negative governing combat attribute");
        const float base = input.mBaseDamage * settings.mWeaponMultiplier;
        const float condition = settings.mConditionBase + settings.mConditionMultiplier * input.mConditionRatio;
        const float skill = settings.mSkillBase + settings.mSkillMultiplier
            * (skillValue(input.mSkill, input.mLuck, settings) * percentScale);
        const float attribute = settings.mAttributeBase + settings.mAttributeMultiplier
            * (static_cast<float>(std::min(input.mAttribute, AttributeCap)) * percentScale);
        const float fatigue = input.mIgnoreFatigue ? 1.f : fatigueValue(input.mFatigueRatio, settings);
        return checkedFloat(double(base) * condition * skill * attribute * fatigue * input.mAttackMultiplier);
    }
    float addWeaponAttackBonus(float damage, std::int32_t bonus)
    {
        finite(damage);
        return checkedFloat(double(bonus) + damage);
    }

    void validateHandToHandSettings(const HandToHandSettings& settings)
    {
        for (float value : { settings.mSkillBase, settings.mSkillMultiplier, settings.mStrengthBase,
                 settings.mStrengthMultiplier, settings.mHealthMinimum, settings.mHealthMaximum,
                 settings.mFatigueBase, settings.mFatigueMultiplier })
            nonnegative(value);
        if (settings.mHealthMinimum > settings.mHealthMaximum)
            throw std::invalid_argument("reversed native hand damage range");
    }

    bool nativeBlockingPosture(std::optional<std::int16_t> processAction)
    {
        return processAction == ESM4::ProcessAction::Block;
    }

    bool nativeScriptKnockedState(std::int8_t processState) noexcept
    {
        return processState == ESM4::Knocked::Incapacitated || processState == ESM4::Knocked::FatigueEntry;
    }

    bool nativeIsFacingUp(std::optional<float> spineRotation80) noexcept
    {
        return !spineRotation80 || *spineRotation80 > 0;
    }

    bool nativeIsWeaponOut(bool activeProcess, std::uint8_t drawn115) noexcept
    {
        return activeProcess && drawn115 != 0;
    }

    unsigned nativeWeaponAnimationType(bool activeProcess, bool worn, std::optional<std::int8_t> type90) noexcept
    {
        if (!activeProcess || !worn || !type90) return 0;
        switch (*type90)
        {
            case WeaponType::BladeOneHand: case WeaponType::BluntOneHand: return 1;
            case WeaponType::BladeTwoHand: case WeaponType::BluntTwoHand: return 2;
            case WeaponType::Bow: return 3;
            default: return 0;
        }
    }

    BlockContactDisposition blockContactDisposition(const BlockContactInput& input)
    {
        switch (input.mEquipment)
        {
            case BlockEquipment::Shield:
            case BlockEquipment::Weapon:
            case BlockEquipment::Unarmed: break;
            default: throw std::invalid_argument("invalid native block equipment");
        }
        if (!input.mBlocking || input.mParalyzed || input.mBypassBlock || !input.mInsideCone)
            return BlockContactDisposition::None;
        if (input.mEquipment == BlockEquipment::Unarmed && (input.mWeaponAttack || input.mProjectile))
            return BlockContactDisposition::ReactionOnly;
        return BlockContactDisposition::Absorb;
    }

    void validateBlockSettings(const BlockSettings& settings)
    {
        for (float value : { settings.mSkillBase, settings.mSkillMultiplier, settings.mMaximum,
                 settings.mWeaponMultiplier, settings.mUnarmedMultiplier })
            nonnegative(value);
        if (settings.mMaximum > 1.f)
            throw std::invalid_argument("native maximum block fraction exceeds one");
    }

    HandToHandDamage handToHandDamage(const HandToHandInput& input, const HandToHandSettings& settings,
        const PhysicalCombatSettings& physical)
    {
        validatePhysicalCombatSettings(physical);
        validateHandToHandSettings(settings);
        if (input.mStrength < 0)
            throw std::invalid_argument("negative native hand damage strength");
        finite(input.mFatigueRatio);
        const float skill = settings.mSkillBase + settings.mSkillMultiplier
            * (skillValue(input.mSkill, input.mLuck, physical) * percentScale);
        const float strength = settings.mStrengthBase + settings.mStrengthMultiplier
            * (static_cast<float>(std::min(input.mStrength, AttributeCap)) * percentScale);
        const float fatigue = fatigueValue(input.mFatigueRatio, physical);
        const float factor = std::min(1.f, checkedFloat(strength * skill * fatigue));
        HandToHandDamage result;
        result.mHealth = checkedFloat(settings.mHealthMinimum + (settings.mHealthMaximum - settings.mHealthMinimum) * factor);
        result.mFatigue = input.mSuppressFatigueDamage ? 0.f
            : checkedFloat(result.mHealth * settings.mFatigueMultiplier + settings.mFatigueBase);
        return result;
    }

    HandToHandDamage handToHandContactDamage(const HandToHandContactInput& input,
        const HandToHandSettings& settings, const PhysicalCombatSettings& physical)
    {
        const float ratio = combatFatigueRatio(input.mCurrentFatigue, input.mBaseFatigue);
        return handToHandDamage({input.mSkill, input.mLuck, input.mStrength, ratio,
            input.mVictimKnockedState && *input.mVictimKnockedState != 0}, settings, physical);
    }

    float mitigateContactFatigue(float incomingFatigue, float remainingHealthDamage,
        float unmitigatedHealthDamage)
    {
        nonnegative(incomingFatigue);
        nonnegative(remainingHealthDamage);
        nonnegative(unmitigatedHealthDamage);
        if (incomingFatigue == 0.f)
            return incomingFatigue;
        if (unmitigatedHealthDamage == 0.f)
            throw std::invalid_argument("native contact fatigue ratio has zero Health denominator");
        const float ratio = checkedFloat(remainingHealthDamage / unmitigatedHealthDamage);
        return checkedFloat(incomingFatigue * ratio);
    }

    PhysicalContactDamage physicalContactDamage(const PhysicalContactDamage& incoming,
        float remainingHealth, float difficulty, float difficultyMultiplier, PlayerDamageRole role)
    {
        nonnegative(incoming.mHealth);
        nonnegative(incoming.mFatigue);
        nonnegative(remainingHealth);
        // Original zero/zero produces NaN; the sink's positive comparison then
        // skips Fatigue. Keep that writer selection without publishing NaN AVs.
        const float fatigue = incoming.mHealth == 0.f && remainingHealth == 0.f ? 0.f
            : mitigateContactFatigue(incoming.mFatigue, remainingHealth, incoming.mHealth);
        const float health = difficultyDamage(remainingHealth, difficulty, difficultyMultiplier, role);
        return {health > 0.f ? health : 0.f, fatigue > 0.f ? fatigue : 0.f};
    }

    float blockFraction(const BlockInput& input, const BlockSettings& settings, const PhysicalCombatSettings& physical)
    {
        validatePhysicalCombatSettings(physical);
        validateBlockSettings(settings);
        float equipment;
        switch (input.mEquipment)
        {
            case BlockEquipment::Shield: equipment = 1.f; break;
            case BlockEquipment::Weapon: equipment = settings.mWeaponMultiplier; break;
            case BlockEquipment::Unarmed: equipment = settings.mUnarmedMultiplier; break;
            default: throw std::invalid_argument("invalid native block equipment");
        }
        constexpr double percent = static_cast<double>(0.01f);
        const float skill = checkedFloat(settings.mSkillBase
            + skillValue(input.mSkill, input.mLuck, physical) * percent * settings.mSkillMultiplier);
        return std::min(settings.mMaximum,
            checkedFloat(double(fatigueValue(input.mFatigueRatio, physical)) * skill * equipment));
    }

    float difficultyDamage(float damage, float difficulty, float multiplier, PlayerDamageRole role)
    {
        nonnegative(damage);
        finite(difficulty);
        nonnegative(multiplier);
        if (difficulty < -1.f || difficulty > 1.f)
            throw std::invalid_argument("native difficulty outside normalized slider domain");
        if (role != PlayerDamageRole::Unaffected && role != PlayerDamageRole::Victim
            && role != PlayerDamageRole::Attacker)
            throw std::invalid_argument("invalid player damage role");
        if (role == PlayerDamageRole::Unaffected || difficulty == 0.f)
            return damage;
        const float scaled = checkedFloat(difficulty * multiplier);
        const float factor = difficulty < 0.f ? checkedFloat(1.0 / checkedFloat(1.0 - scaled)) : checkedFloat(1.0 + scaled);
        return role == PlayerDamageRole::Victim ? checkedFloat(double(damage) * factor) : checkedFloat(double(damage) / factor);
    }
    void validateArmorMasterySettings(const ArmorMasterySettings& settings)
    {
        for (auto weight : settings.mCoverage)
            if (weight < 0)
                throw std::invalid_argument("negative native armor coverage weight");
        if (settings.mLightMasterMinimum < 0)
            throw std::invalid_argument("negative native armor mastery minimum");
        for (float factor : {settings.mLightMasterRatingMultiplier, settings.mHeavyExpertWeightMultiplier,
                 settings.mHeavyMasterWeightMultiplier, settings.mLightExpertWeightMultiplier})
            nonnegative(factor);
    }

    std::int32_t armorCoverage(
        const std::array<bool, ESM4::ArmorWearCount>& matchingSlots, const ArmorMasterySettings& settings)
    {
        validateArmorMasterySettings(settings);
        std::int64_t sum = 0;
        for (std::size_t i = 0; i < matchingSlots.size(); ++i)
            if (matchingSlots[i])
                sum += settings.mCoverage[i];
        return static_cast<std::int32_t>(std::min<std::int64_t>(sum, FullPercent));
    }

    float masteryArmorRating(float itemRating, float otherRating, std::int32_t baseLightArmor,
        std::int32_t lightCoverage, std::int32_t heavyCoverage, float maximum,
        const ArmorMasterySettings& settings, const CombatMasterySettings& mastery)
    {
        validateArmorMasterySettings(settings);
        nonnegative(itemRating);
        nonnegative(otherRating);
        nonnegative(maximum);
        for (auto coverage : {lightCoverage, heavyCoverage})
            if (coverage < 0 || coverage > FullPercent)
                throw std::invalid_argument("invalid native armor coverage sum");
        const auto rank = combatMastery(baseLightArmor, mastery);
        if (rank == CombatMastery::Master && heavyCoverage == 0 && lightCoverage >= settings.mLightMasterMinimum)
            itemRating = checkedFloat(itemRating * settings.mLightMasterRatingMultiplier);
        return capArmorRating(checkedFloat(itemRating + otherRating), maximum);
    }

    float wornArmorWeight(float weight, bool heavy, std::int32_t baseSkill, bool worn,
        const ArmorMasterySettings& settings, const CombatMasterySettings& mastery)
    {
        validateArmorMasterySettings(settings);
        nonnegative(weight);
        const auto rank = combatMastery(baseSkill, mastery);
        if (!worn || rank < CombatMastery::Expert)
            return weight;
        const float multiplier = !heavy ? settings.mLightExpertWeightMultiplier
            : rank == CombatMastery::Expert ? settings.mHeavyExpertWeightMultiplier
                                           : settings.mHeavyMasterWeightMultiplier;
        return checkedFloat(weight * multiplier);
    }

    void validateArmorRatingSettings(const ArmorRatingSettings& settings)
    {
        for (float value : { settings.mSkillBase, settings.mSkillMaximum,
                 settings.mConditionBase, settings.mConditionMultiplier })
            nonnegative(value);
        if (settings.mSkillBase > settings.mSkillMaximum)
            throw std::invalid_argument("reversed native armor skill range");
    }

    float armorRating(const ArmorRatingInput& input, const ArmorRatingSettings& settings,
        const PhysicalCombatSettings& physical)
    {
        validateArmorRatingSettings(settings);
        validatePhysicalCombatSettings(physical);
        nonnegative(input.mConditionRatio);
        // The native caller converts hundredths to integral armor units first.
        constexpr int hundredthsPerUnit = 100;
        const auto base = input.mBaseHundredths / hundredthsPerUnit;
        const float range = checkedFloat(settings.mSkillMaximum - settings.mSkillBase);
        const float skill = skillValue(input.mSkill, input.mLuck, physical);
        const float scaled = checkedFloat((settings.mSkillBase + double(skill) / effectiveSkillCap * range) * base);
        const float floored = std::max(1.f, std::floor(scaled));
        const float condition = checkedFloat(settings.mConditionBase
            + double(input.mConditionRatio) * settings.mConditionMultiplier);
        return checkedFloat(double(floored) * condition);
    }

    float nativeEquippedArmorRating(const ArmorRatingInput& input, const ArmorRatingSettings& settings,
        const PhysicalCombatSettings& physical)
    {
        const float amount = armorRating(input, settings, physical);
        // Any positive fractional wear costs a whole condition point.
        if (double(amount) > std::numeric_limits<std::int32_t>::max())
            throw std::invalid_argument("native equipped armor rating exceeds supported int32 domain");
        return checkedFloat(std::ceil(double(amount)));
    }

    float capArmorRating(float total, float maximum)
    {
        nonnegative(total);
        nonnegative(maximum);
        return maximum == 0.f ? total : std::min(total, maximum);
    }
    std::array<float, 3> nativeDroppedReferenceRotation(const std::array<float, 9>& rotation)
    {
        const auto pose = droppedItemPlacement(rotation, {});
        return {pose.mPosition.rot[0], pose.mPosition.rot[1], pose.mPosition.rot[2]};
    }

    DropExtraOwnerSelection selectDropExtraOwner(std::uint32_t nativeActorState,
        bool hasExistingOwner, bool cellHasOwner, std::int32_t basePrice, float threshold)
    {
        if (!std::isfinite(threshold))
            throw std::invalid_argument("nonfinite native drop ownership threshold");
        const bool inactive = NativeLife::skipHealthCallback(nativeActorState);
        if (hasExistingOwner && !inactive)
            return DropExtraOwnerSelection::KeepExisting;
        // Keep integer prices distinct above the precision limit of a float.
        if (cellHasOwner && (inactive || double(basePrice) <= double(threshold)))
            return DropExtraOwnerSelection::PlayerBase;
        return inactive ? DropExtraOwnerSelection::ClearExisting : DropExtraOwnerSelection::KeepExisting;
    }

}
