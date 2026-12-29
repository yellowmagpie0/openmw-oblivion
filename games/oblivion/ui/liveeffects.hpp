#pragma once

#include "hudmeter.hpp"

#include <components/esm/refid.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/esm4/loadspel.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace MWBase
{
    class World;
}

namespace Oblivion::Ui
{
    // A resolved application belongs to the recipient. Do not recover its
    // potency from the base spell, a carried item or the current skill.
    struct LiveEffect
    {
        std::uint32_t mCode;
        std::uint32_t mActorValue;
        float mMagnitude;
        std::optional<float> mRemaining;
        float mDuration = 0;
        const ESM4::SpellScriptEffect* mScript = nullptr; // Borrowed from the winning record.
        std::optional<float> mElapsed = {};

        ESM4::SpellEffect display() const
        {
            return { mCode, static_cast<unsigned>(std::round(std::abs(mMagnitude))), 0,
                static_cast<unsigned>(mDuration), ESM4::SpellEffect::Self, mActorValue,
                mScript ? std::optional{ *mScript } : std::nullopt };
        }

        friend bool operator==(const LiveEffect&, const LiveEffect&) = default;
    };

    struct SourceState
    {
        ESM::RefId mId;
        std::vector<LiveEffect> mEffects;
        bool mPoison = false;

        bool permanent() const
        {
            return std::ranges::none_of(mEffects, [](const auto& effect) { return effect.mRemaining.has_value(); });
        }

        friend bool operator==(const SourceState&, const SourceState&) = default;
    };

    struct LiveSource : SourceState
    {
        std::string_view mName; // Record storage, borrowed for this frame.
    };

    std::vector<LiveSource> playerEffects(MWBase::World& world);

    // Some effects predate the general magic application list. Project
    // their actual recipients and amounts as well, without replaying instant
    // effects from the same drink, spell or weapon.
    template <class Visitor>
    void visitActorEffects(const ESM4::RuntimeActorValues& actor, Visitor&& visit)
    {
        using ESM::fourCC;
        namespace AV = ESM4::AV;
        if (actor.mPassiveAbilities)
            for (const auto& ability : *actor.mPassiveAbilities)
                for (const auto& effect : ability.mEffects)
                    visit(ability.mSpell, LiveEffect{ effect.mCode, effect.mActorValue, effect.mStoredMagnitude, {} });

        for (const auto& effect : actor.mFortifyEffects)
        {
            const auto av = effect.mActorValue;
            const auto code = av == AV::Health ? fourCC("FOHE")
                : av == AV::Magicka            ? fourCC("FOSP")
                : effect.mMagnitude < 0        ? fourCC("DRAT")
                                               : fourCC("FOAT");
            visit(effect.mSpell, LiveEffect{ code, av, effect.mMagnitude, effect.mRemaining });
        }
        if (const auto& effect = actor.mBuoyancy)
        {
            visit(effect->mSpell, LiveEffect{ fourCC("WABR"), AV::WaterBreathing, 1, effect->mRemaining });
            visit(effect->mSpell, LiveEffect{ fourCC("FTHR"), AV::Encumbrance, effect->mMagnitude, effect->mRemaining });
        }
        if (const auto& effect = actor.mFrostShell)
            visit(effect->mSpell, LiveEffect{ fourCC("FRSH"), AV::ResistFrost, effect->mMagnitude, effect->mRemaining });
        for (const auto& effect : actor.mScrollChameleon)
            visit(effect.mScroll, LiveEffect{ fourCC("CHML"), AV::Chameleon, effect.mMagnitude,
                effect.mDuration - effect.mElapsed, effect.mDuration, nullptr, effect.mElapsed });
        for (const auto& effect : actor.mPotionAttributeEffects)
            for (const auto& modifier : effect.mModifiers)
                visit(effect.mPotion, LiveEffect{ modifier.mDelta < 0 ? fourCC("DRAT") : fourCC("FOAT"),
                    modifier.mAttribute, modifier.mDelta, effect.mDuration - effect.mElapsed, effect.mDuration,
                    nullptr, effect.mElapsed });
        for (const auto& effect : actor.mPotionLightEffects)
            visit(effect.mPotion, LiveEffect{ fourCC("LGHT"), 0, effect.mMagnitude,
                effect.mDuration - effect.mElapsed, effect.mDuration, nullptr, effect.mElapsed });
        for (const auto& effect : actor.mIngredientRestoration)
        {
            const auto code = effect.mActorValue == AV::Endurance ? fourCC("REAT")
                : effect.mActorValue == AV::Health ? (effect.mMagnitude < 0 ? fourCC("DRHE") : fourCC("REHE"))
                                                   : (effect.mMagnitude < 0 ? fourCC("DGFA") : fourCC("REFA"));
            visit(effect.mIngredient, LiveEffect{ code, effect.mActorValue, effect.mMagnitude,
                effect.mDuration - effect.mElapsed, effect.mDuration, nullptr, effect.mElapsed });
        }
        for (const auto& effect : actor.mWeaponPoisonEffects)
            visit(effect.mPoison, LiveEffect{ fourCC("DGHE"), AV::Health, effect.mMagnitude,
                effect.mDuration - effect.mElapsed, effect.mDuration, nullptr, effect.mElapsed }, true);
        for (const auto& effect : actor.mMeleeEnchantmentModifiers)
        {
            // Damage over time can be elemental. Resolve that code from
            // the source when recovering the original duration.
            std::uint32_t code = 0;
            switch (effect.mActorValue)
            {
                case AV::ResistMagic: code = fourCC("WKMA"); break;
                case AV::ResistShock: code = fourCC("WKSH"); break;
                case AV::Acrobatics:
                case AV::Speechcraft: code = fourCC("ABSK"); break;
                case AV::Silence: code = fourCC("SLNC"); break;
                case ESM4::RuntimeMeleeEnchantmentModifier::TurnUndead: code = fourCC("TURN"); break;
            }
            visit(effect.mEnchantment, LiveEffect{ code, effect.mActorValue, effect.mDelta, effect.mRemaining });
        }
        for (const auto& effect : actor.mTimedMagic)
        {
            LiveEffect live{ effect.mCode, effect.mActorValue, effect.mMagnitude, {} };
            if (effect.mOrigin != ESM4::MagicOrigin::Apparel)
            {
                live.mDuration = effect.mDuration;
                live.mRemaining = effect.mDuration - effect.mElapsed;
                live.mElapsed = effect.mElapsed;
            }
            visit(effect.mSource, live, effect.mOrigin == ESM4::MagicOrigin::Poison);
        }
    }

    struct EffectClock
    {
        std::size_t mSource;
        std::uint32_t mCode;
        std::uint32_t mActorValue;
        EffectTimer mTimer;
        float mAge = 0;
        std::string mOrder;
    };

    // Keep the slot of the first dose and the timer of the last one to
    // expire. The magic page still needs all the original contributions.
    inline std::vector<EffectClock> effectClocks(std::span<const LiveSource> sources,
        const std::function<std::string(const LiveEffect&)>& order = {})
    {
        std::vector<EffectClock> clocks;
        for (std::size_t i = 0; i < sources.size(); ++i)
            for (const auto& effect : sources[i].mEffects)
            {
                if (!effect.mRemaining || *effect.mRemaining <= 0)
                    continue;
                auto it = std::ranges::find_if(clocks, [&](const EffectClock& clock) {
                    return clock.mCode == effect.mCode && clock.mActorValue == effect.mActorValue
                        && (!effect.mScript || clock.mSource == i);
                });
                const bool first = it == clocks.end();
                if (first)
                    it = clocks.insert(it, { i, effect.mCode, effect.mActorValue, {}, 0, {} });
                it->mTimer.include(*effect.mRemaining, effect.mDuration);
                // Equal-age clocks must stay tied even with different
                // durations. Reconstructing age from rounded remaining time
                // can swap their HUD positions on consecutive frames.
                const float age = effect.mElapsed.value_or(effect.mDuration - *effect.mRemaining);
                if (first || age > it->mAge)
                {
                    it->mAge = age;
                    it->mSource = i;
                    if (order)
                        it->mOrder = sources[i].mEffects.size() > 1 ? order(effect) : std::string{};
                }
            }
        // An earlier drink keeps its slots even when both were taken
        // without leaving inventory. Order just the clocks that arrived
        // together from one source like the Active Effects page.
        std::ranges::stable_sort(clocks, [](const EffectClock& a, const EffectClock& b) {
            if (a.mAge != b.mAge)
                return a.mAge > b.mAge;
            if (a.mSource != b.mSource)
                return a.mSource < b.mSource;
            return a.mOrder < b.mOrder;
        });
        return clocks;
    }
}
