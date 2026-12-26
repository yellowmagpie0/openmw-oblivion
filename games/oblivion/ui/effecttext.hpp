#pragma once

#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>

#include <array>
#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    // The English master omits the sentence fragments that are normally
    // built into the game. Use the editor's XML field labels in that case.
    struct EffectLabels
    {
        std::array<std::string, 3> mRanges;
        std::array<std::string, 2> mPoints;
        std::array<std::string, 2> mSeconds;
        std::string mFor, mIn, mOn, mFeet;
        std::string mDuration, mArea;

        std::string describe(std::string text, const ESM4::SpellEffect& effect, unsigned flags, bool range) const
        {
            using namespace ESM4::EffectProfile;
            const auto append = [&](std::string_view word) {
                if (word.empty())
                    return;
                if (!text.empty() && text.back() != ' ' && word.front() != ' ')
                    text += ' ';
                text += word;
            };
            if (effect.mMagnitude && !(flags & NoMagnitude))
            {
                append(std::to_string(effect.mMagnitude));
                append(effect.mId == ESM::fourCC("LGHT") ? mFeet : mPoints[effect.mMagnitude != 1]);
            }
            if (effect.mDuration && !(flags & NoDuration))
            {
                append(mFor.empty() ? mDuration : mFor);
                append(std::to_string(effect.mDuration));
                append(mSeconds[effect.mDuration != 1]);
            }
            if (effect.mArea && effect.mRange != ESM4::SpellEffect::Self && !(flags & NoArea))
            {
                append(mIn.empty() ? mArea : mIn);
                append(std::to_string(effect.mArea));
                append(mFeet);
            }
            if (range && effect.mRange < mRanges.size() && !mRanges[effect.mRange].empty())
            {
                append(mOn);
                append(mRanges[effect.mRange]);
            }
            return text;
        }
    };
}
