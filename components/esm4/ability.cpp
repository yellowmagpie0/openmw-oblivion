#include <components/esm4/randomdraw.hpp>
#include <components/esm4/effectprofiles.hpp>
#include "ability.hpp"
#include "actorvalueids.hpp"

#include "loadmgef.hpp"
#include "loadspel.hpp"

#include <bit>
#include <algorithm>
#include <array>
#include <cmath>
#include <charconv>
#include <string>
#include <stdexcept>

namespace ESM4
{
    bool diseaseTransferSucceeds(std::int32_t resistance, float base, float multiplier,
        std::uint8_t percentile)
    {
        if (!std::isfinite(base) || !std::isfinite(multiplier) || !ESM4::RandomDraw::validPercentile(percentile))
            throw std::invalid_argument("invalid native disease transfer inputs");
        const float chance
            = static_cast<float>(double(base) + (double(FullPercent) - std::min(resistance, FullPercent)) * multiplier);
        if (!std::isfinite(chance))
            throw std::invalid_argument("native disease transfer chance overflow");
        return percentile <= chance;
    }

    void CombatParalysisState::validate() const
    {
        if (!std::isfinite(mDuration) || mDuration < 0 || !std::isfinite(mElapsed)
            || mElapsed < 0 || mElapsed > mDuration || (!mApplied && mElapsed != 0)
            || (mRemoved && (!mApplied || !mTerminated))
            || (mApplied && !mTerminated && mElapsed >= mDuration))
            throw std::invalid_argument("invalid native combat paralysis lifecycle");
    }

    CombatParalysisUpdate updateCombatParalysis(CombatParalysisState state, float duration)
    {
        state.validate();
        if (!std::isfinite(duration))
            throw std::invalid_argument("nonfinite native combat paralysis frame");
        CombatParalysisUpdate result{state};
        auto& next = result.mState;
        if (duration > 0 && !next.mTerminated)
        {
            if (!next.mApplied)
            {
                next.mApplied = true;
                result.mApply = true;
            }
            next.mElapsed = static_cast<float>(std::min(double(next.mDuration), double(next.mElapsed) + duration));
            if (next.mElapsed >= next.mDuration)
                next.mTerminated = true;
        }
        if (next.mApplied && next.mTerminated && !next.mRemoved)
        {
            next.mRemoved = true;
            result.mRemove = true;
        }
        next.validate();
        return result;
    }

    CombatParalysisUpdate cancelCombatParalysis(CombatParalysisState state, bool immediate)
    {
        state.validate();
        state.mTerminated = true;
        return immediate ? updateCombatParalysis(state, 0) : CombatParalysisUpdate{state};
    }

    float nativeEffectResistanceMultiplier(float generalResistance, float effectResistance)
    {
        if (!std::isfinite(generalResistance) || !std::isfinite(effectResistance))
            throw std::invalid_argument("nonfinite native effect resistance");
        if (generalResistance >= FullPercent || effectResistance >= FullPercent)
            return 0.f;
        const float general = static_cast<float>(double(generalResistance) / FullPercent);
        const float specific = static_cast<float>(double(effectResistance) / FullPercent);
        const float remaining = static_cast<float>(1. - double(general));
        const float product = static_cast<float>(double(remaining) * specific);
        const float combined = static_cast<float>(double(general) + product);
        const float result = static_cast<float>(1. - double(combined));
        if (!std::isfinite(result))
            throw std::invalid_argument("native effect resistance overflow");
        return result;
    }

    std::optional<LoadedEffectSetting> compiledPassiveValueModifierDefinition(std::uint32_t code)
    {
        // Reviewed initializer arguments; editable facts/provenance are in
        // docs/oblivion/M15-PASSIVE-ABILITY-DEFAULTS.json.
        static constexpr std::array definitions{
            std::pair{ESM::fourCC("CHML"), LoadedEffectSetting{0x100007a, AV::Chameleon}},
            std::pair{ESM::fourCC("INVI"), LoadedEffectSetting{0x1000172, AV::Invisibility}},
            std::pair{ESM::fourCC("WABR"), LoadedEffectSetting{0x1000172, AV::WaterBreathing}},
            std::pair{ESM::fourCC("WKFI"), LoadedEffectSetting{0x100007f, AV::ResistFire}},
            std::pair{ESM::fourCC("WKFR"), LoadedEffectSetting{0x100007f, AV::ResistFrost}},
            std::pair{ESM::fourCC("WKSH"), LoadedEffectSetting{0x100007f, AV::ResistShock}},
            std::pair{ESM::fourCC("WKMA"), LoadedEffectSetting{0x100007f, AV::ResistMagic}},
            std::pair{ESM::fourCC("WKPO"), LoadedEffectSetting{0x100007f, AV::ResistPoison}},
            std::pair{ESM::fourCC("STMA"), LoadedEffectSetting{0x1000112, AV::StuntedMagicka}},
            std::pair{ESM::fourCC("SABS"), LoadedEffectSetting{0x1000072, AV::SpellAbsorbChance}},
            std::pair{ESM::fourCC("FOSK"), LoadedEffectSetting{0x80072, 0}},
            std::pair{ESM::fourCC("FOAT"), LoadedEffectSetting{0x100072, 0}},
            std::pair{ESM::fourCC("FTHR"), LoadedEffectSetting{0x1000076, AV::Encumbrance}},
            std::pair{ESM::fourCC("DRAT"), LoadedEffectSetting{0x100077, 0}},
            std::pair{ESM::fourCC("DRHE"), LoadedEffectSetting{0x1000077, AV::Health}},
            std::pair{ESM::fourCC("FOHE"), LoadedEffectSetting{0x1000072, AV::Health}},
            std::pair{ESM::fourCC("FOSP"), LoadedEffectSetting{0x1000072, AV::Magicka}},
            std::pair{ESM::fourCC("FISH"), LoadedEffectSetting{0x100007a, AV::ResistFire}},
            std::pair{ESM::fourCC("FRSH"), LoadedEffectSetting{0x100007a, AV::ResistFrost}},
            std::pair{ESM::fourCC("LISH"), LoadedEffectSetting{0x100007a, AV::ResistShock}},
            std::pair{ESM::fourCC("RFLC"), LoadedEffectSetting{0x100007a, AV::SpellReflectChance}},
            std::pair{ESM::fourCC("REDG"), LoadedEffectSetting{0x100001a, AV::ReflectDamage}},
            std::pair{ESM::fourCC("RSFI"), LoadedEffectSetting{0x100007a, AV::ResistFire}},
            std::pair{ESM::fourCC("RSFR"), LoadedEffectSetting{0x100007a, AV::ResistFrost}},
            std::pair{ESM::fourCC("RSSH"), LoadedEffectSetting{0x100007a, AV::ResistShock}},
            std::pair{ESM::fourCC("RSMA"), LoadedEffectSetting{0x100007a, AV::ResistMagic}},
            std::pair{ESM::fourCC("RSDI"), LoadedEffectSetting{0x100007a, AV::ResistDisease}},
            std::pair{ESM::fourCC("RSNW"), LoadedEffectSetting{0x100007a, AV::ResistNormalWeapons}},
            std::pair{ESM::fourCC("RSPO"), LoadedEffectSetting{0x100007a, AV::ResistPoison}},
            std::pair{ESM::fourCC("RSPA"), LoadedEffectSetting{0x100007a, AV::ResistParalysis}}
        };
        for (const auto& [candidate, definition] : definitions)
            if (candidate == code)
                return definition;
        return std::nullopt;
    }

    LoadedEffectSetting mergeLoadedEffectSetting(LoadedEffectSetting previous, const EffectSettingData& authored)
    {
        // Original editable flag tables B03418/B034C4, followed by the
        // preserved static ActorValue branch and projectile-bit clearing.
        constexpr std::uint32_t editable = 0x0fe03c00;
        auto flags = (previous.mFlags & ~editable) | (authored.mFlags & editable);
        auto data = authored.mAssociatedData;
        if (previous.mFlags & EffectProfile::StaticActorValue)
        {
            flags |= EffectProfile::StaticActorValue;
            data = previous.mData;
        }
        flags &= ~0x00200000;
        return {flags, data};
    }

    namespace
    {
        std::string comparisonQuantity(float value)
        {
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite native passive comparison quantity");
            const double absolute = std::abs(double(value));
            std::string result;
            if (absolute < 16777216.)
            {
                const auto ticks = static_cast<std::uint64_t>(std::floor(absolute * 10. + .5));
                result = std::to_string(ticks / 10) + "." + char('0' + ticks % 10);
            }
            else
            {
                std::array<char, 80> buffer{};
                if (absolute < 1.e17)
                {
                    const auto conversion = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
                        absolute, std::chars_format::fixed, 0);
                    if (conversion.ec != std::errc{})
                        throw std::invalid_argument("native passive comparison conversion failed");
                    result.assign(buffer.data(), conversion.ptr);
                }
                else
                {
                    // Original CRT floating conversion retains seventeen significant
                    // decimal digits even when formatting a much larger integer.
                    const auto conversion = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
                        absolute, std::chars_format::scientific, 16);
                    if (conversion.ec != std::errc{})
                        throw std::invalid_argument("native passive comparison conversion failed");
                    const std::string_view scientific(buffer.data(), conversion.ptr - buffer.data());
                    const auto exponentAt = scientific.find('e');
                    int exponent = 0;
                    auto exponentStart = scientific.data() + exponentAt + 1;
                    if (*exponentStart == '+')
                        ++exponentStart;
                    const auto parsed = std::from_chars(exponentStart, scientific.data() + scientific.size(), exponent);
                    if (parsed.ec != std::errc{} || exponent < 16)
                        throw std::invalid_argument("native passive comparison exponent conversion failed");
                    for (char digit : scientific.substr(0, exponentAt))
                        if (digit != '.')
                            result += digit;
                    result.append(static_cast<std::size_t>(exponent + 1) - result.size(), '0');
                }
                result += ".0";
            }
            if (std::signbit(value))
                result.insert(result.begin(), '-');
            return result;
        }
    }

    std::string passiveEffectComparisonKey(std::uint32_t flags, std::uint32_t school,
        std::string_view name, float magnitude, float duration)
    {
        constexpr std::size_t comparisonNameBytes = 30;
        constexpr float omittedQuantity = 1000.f;
        constexpr std::string_view schools = "ceadfb";
        std::string result(1, school < schools.size() ? schools[school] : 'z');
        for (unsigned char character : name.substr(0, comparisonNameBytes))
        {
            if (character == 0)
                break;
            if (character > 127)
                throw std::invalid_argument("unsupported non-ASCII native passive comparison name");
            result += character >= 'A' && character <= 'Z' ? char(character + ('a' - 'A')) : char(character);
        }
        result += comparisonQuantity(flags & EffectProfile::NoMagnitude ? omittedQuantity : magnitude);
        result += comparisonQuantity(flags & EffectProfile::NoDuration ? omittedQuantity : duration);
        return result;
    }

    std::optional<DefaultCombatParalysisAdmission> resolveDefaultCombatParalysisAdmission(
        std::span<const CombatParalysisState> prior, float generalResistance, float paralysisResistance,
        float casterPower)
    {
        if (!std::isfinite(casterPower) || casterPower < 0.f)
            throw std::invalid_argument("invalid native default paralysis caster power");
        for (const auto& state : prior)
            state.validate();
        const float factor = nativeEffectResistanceMultiplier(generalResistance, paralysisResistance);
        if (factor <= 0.f)
            return std::nullopt;
        const float initialDuration = static_cast<float>(10. * double(casterPower));
        const float duration = static_cast<float>(double(initialDuration) * factor);
        if (!std::isfinite(duration))
            throw std::invalid_argument("native default paralysis duration overflow");
        DefaultCombatParalysisAdmission result;
        result.mIncoming.mDuration = duration;
        result.mIncoming.validate();
        result.mInsertion = prior.size();
        // Same MGEF/name/school and NoMagnitude sentinel give a common prefix.
        // Keep the verified decimal/string comparison, rather than sorting
        // numerically by duration. The incoming key wins equality in416650.
        const auto key = passiveEffectComparisonKey(0x100, 3, {}, 1.f, duration);
        for (std::size_t i = 0; i < prior.size(); ++i)
        {
            if (!result.mReplaced && !prior[i].mTerminated)
            {
                result.mReplaced = i;
                result.mReplacement = cancelCombatParalysis(prior[i], true);
            }
            if (result.mInsertion == prior.size()
                && key <= passiveEffectComparisonKey(0x100, 3, {}, 1.f, prior[i].mDuration))
                result.mInsertion = i;
        }
        return result;
    }

    ValueModifierEffectInputs resolveValueModifierEffectInputs(const SpellEffect& effect, LoadedEffectSetting setting)
    {
        return { setting.mFlags & EffectProfile::StaticActorValue ? setting.mData : effect.mActorValue,
            setting.mFlags & EffectProfile::NoMagnitude
                ? 1.f
                : static_cast<float>(std::bit_cast<std::int32_t>(effect.mMagnitude)),
            setting.mFlags & EffectProfile::NoDuration
                ? 0.f
                : static_cast<float>(std::bit_cast<std::int32_t>(effect.mDuration)) };
    }

    namespace
    {
        float storedDelta(double value)
        {
            const float result = static_cast<float>(value);
            if (!std::isfinite(result))
                throw std::invalid_argument("native value-modifier arithmetic overflow");
            return result;
        }
    }

    bool valueModifierRequiresCurrent(std::uint32_t actorValue, std::uint32_t code, float delta)
    {
        if (actorValue >= AV::Count || !std::isfinite(delta))
            throw std::invalid_argument("invalid native value-modifier clamp input");
        return actorValue <= AV::Speechcraft && actorValue != AV::Fatigue && code != ESM::fourCC("ABHE") && delta <= 0.f;
    }

    float clampValueModifierDelta(std::uint32_t actorValue, std::uint32_t code,
        float delta, std::optional<float> current)
    {
        if (!valueModifierRequiresCurrent(actorValue, code, delta))
            return delta;
        if (!current || !std::isfinite(*current))
            throw std::invalid_argument("native value-modifier clamp requires finite current value");
        const float sum = storedDelta(double(*current) + double(delta));
        return sum < 0.f ? storedDelta(double(delta) - double(sum)) : delta;
    }

    std::optional<float> initialValueModifierRemovalDamage(std::uint32_t actorValue,
        std::uint32_t code, float storedMagnitude, std::optional<float> current)
    {
        // Validate the owned AV and finite magnitude even on the no-write path.
        valueModifierRequiresCurrent(actorValue, code, storedMagnitude);
        if (storedMagnitude <= 0.f)
            return std::nullopt;
        return storedDelta(double(clampValueModifierDelta(actorValue, code, -storedMagnitude, current))
            + double(storedMagnitude));
    }

}
