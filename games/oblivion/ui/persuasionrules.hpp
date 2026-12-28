#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>

namespace Oblivion::Persuasion
{
    // Clockwise from the top of the installed wheel.
    enum Action { Admire, Joke, Coerce, Boast };
    constexpr int ActionCount = 4;

    inline int hit(float x, float y)
    {
        const auto distance = x * x + y * y;
        if (distance < 0.01f || distance > 1.f)
            return -1;
        return std::abs(x) > std::abs(y) ? x > 0.f ? Joke : Boast : y > 0.f ? Coerce : Admire;
    }

    struct BribeSettings
    {
        float mBase = 2.f;
        float mScale = 1.f;
        float mCurve = .75f;
        float mPersuasionMod = .3f;
    };

    struct Round
    {
        std::array<int, ActionCount> mReactions{ -2, -1, 1, 2 };
        std::array<int, ActionCount> mSizes{ 1, 2, 3, 4 };
        unsigned mUsed = 0;
        bool mPlaying = false;
        bool mCanRotate = false;
        float mTime = 0;
        int mSpeech = 0;
        int mLimit = 0;
        int mAdvantage = 0;
        int mTargetLevel = 1;
        BribeSettings mBribe;

        // Keep the same four attitudes throughout a conversation and after
        // reloading. The starting wedge order changes with each round.
        void prepare(std::uint32_t actor, int speech, int targetSpeech, int targetLevel, BribeSettings settings = {})
        {
            *this = Round{};
            std::shuffle(mReactions.begin(), mReactions.end(), std::minstd_rand{ actor });
            mSpeech = std::clamp(speech, 0, 100);
            mAdvantage = mSpeech - std::clamp(targetSpeech, 0, 100);
            mTargetLevel = std::max(targetLevel, 1);
            mBribe = settings;
            mLimit = 62 + static_cast<int>(std::ceil(mAdvantage / 3.));
        }

        bool start(int disposition, unsigned seed)
        {
            if (mPlaying || disposition >= mLimit)
                return false;
            mUsed = 0;
            mPlaying = true;
            mCanRotate = mSpeech >= 25;
            mTime = 0;
            std::shuffle(mSizes.begin(), mSizes.end(), std::minstd_rand{ seed });
            return true;
        }

        bool selectable(int i) const
        {
            return mPlaying && i >= 0 && i < ActionCount && !(mUsed & (1u << i));
        }

        bool rotate()
        {
            if (!mPlaying || !mCanRotate)
                return false;
            mCanRotate = false;
            std::rotate(mSizes.rbegin(), mSizes.rbegin() + 1, mSizes.rend());
            return true;
        }

        // Approximate the size and skill scaling while retaining distinct
        // positive and negative reactions, and the rank benefits.
        int score(int i) const
        {
            if (!selectable(i))
                return 0;
            const int base = mReactions[i] * mSizes[i];
            return base < 0 ? (mSpeech >= 75 ? (base - 1) / 2 : base) : base + (base * mSpeech + 99) / 100;
        }

        int choose(int i, int disposition)
        {
            if (!selectable(i))
                return 0;
            const int delta = std::clamp(score(i), -disposition, std::max(0, mLimit - disposition));
            mUsed |= 1u << i;
            mPlaying = mUsed != 15;
            std::rotate(mSizes.rbegin(), mSizes.rbegin() + 1, mSizes.rend());
            return delta;
        }

        int decay(float dt)
        {
            if (!mPlaying)
                return 0;
            mTime += std::clamp(dt, 0.f, 10.f);
            const float interval = mSpeech >= 50 ? 4.f : 2.f;
            const int points = static_cast<int>(mTime / interval);
            mTime -= points * interval;
            return points;
        }

        int bribeCost(int level) const
        {
            // Approximate the installed quotes. The player level has ten
            // times the weight of the speaker's, before applying the curve.
            const double difficulty = std::max(1, level)
                + (mTargetLevel + mBribe.mPersuasionMod * (100 - mAdvantage)) / 10.;
            const double quote = mBribe.mScale * std::pow(difficulty, mBribe.mBase * mBribe.mCurve);
            const auto cost = static_cast<int>(std::clamp(quote, 1., double(std::numeric_limits<int>::max())));
            return mSpeech >= 100 ? std::max(1, cost / 2) : cost;
        }

        int bribeGain(int disposition) const
        {
            // A bribe can still help above the wheel's limit. Its bonus
            // drops on each payment until the speaker can no longer be bought.
            const int current = std::clamp(disposition, 0, 100);
            const double gain = mBribe.mPersuasionMod * (75. - current + mAdvantage / 3.);
            return static_cast<int>(std::clamp(std::round(gain), 0., 100. - current));
        }
    };
}
