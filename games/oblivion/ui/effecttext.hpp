#pragma once

#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadspel.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace MWBase { class World; }
namespace MWWorld { class ESMStore; }

namespace Oblivion::Ui
{
    std::string spellIcon(const MWWorld::ESMStore& store, std::span<const ESM4::SpellEffect> effects);

    inline unsigned effectDisplayFlags(const ESM4::EffectSetting& setting)
    {
        // Some units are fixed by the effect type. For example, the master
        // omits the percentage bit for Resist Fire. Use the same merged
        // flags as the loaded actor value modifier when available.
        if (setting.mPassiveValueModifierDefinition)
            return setting.mPassiveValueModifierDefinition->mFlags;
        return setting.mData ? setting.mData->mFlags : 0;
    }

    // The English master omits the sentence fragments that are normally
    // built into the game. Use the editor's XML field labels in that case.
    struct EffectLabels
    {
        std::array<std::string, 3> mRanges;
        std::array<std::string, 2> mPoints;
        std::array<std::string, 2> mSeconds;
        std::string mFor, mIn, mOn, mFeet;
        std::string mDuration, mArea;
        std::string mPercent, mLevel;
        float mLevelMultiplier = 0.25f;
        std::array<std::string, ESM4::AV::AttributeCount> mAttributes;
        std::string mAttribute, mSkill;

        std::string name(const MWWorld::ESMStore& store, const ESM4::EffectSetting& definition,
            const ESM4::SpellEffect& effect) const;
        std::string describe(const MWWorld::ESMStore& store, const ESM4::EffectSetting& definition,
            const ESM4::SpellEffect& effect, bool range) const;

        std::string describePotion(const MWWorld::ESMStore& store, std::span<const ESM4::SpellEffect> effects) const;

        std::string describe(std::string text, const ESM4::SpellEffect& effect, unsigned flags, bool range,
            std::string_view lock = {}) const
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
                // The formatter tests the loaded MGEF's display flags in
                // this order, including when several bits are present.
                constexpr unsigned percent = 0x8, level = 0x40000000, distance = 0x80000000;
                if (!lock.empty())
                    append(lock);
                else if (flags & percent)
                {
                    append(std::to_string(effect.mMagnitude));
                    append(mPercent.empty() ? "%" : std::string_view(mPercent));
                }
                else if (flags & level)
                {
                    append(mLevel);
                    const double scaled = effect.mMagnitude * (std::isfinite(mLevelMultiplier) ? mLevelMultiplier : 0.25);
                    append(std::to_string(static_cast<unsigned>(
                        std::clamp(scaled, 0., static_cast<double>(std::numeric_limits<unsigned>::max())))));
                }
                else
                {
                    append(std::to_string(effect.mMagnitude));
                    append(flags & distance ? mFeet : mPoints[effect.mMagnitude != 1]);
                }
            }
            if (effect.mArea && effect.mRange != ESM4::SpellEffect::Self && !(flags & NoArea))
            {
                append(mIn.empty() ? mArea : mIn);
                append(std::to_string(effect.mArea));
                append(mFeet);
            }
            if (effect.mDuration && !(flags & NoDuration))
            {
                append(mFor.empty() ? mDuration : mFor);
                append(std::to_string(effect.mDuration));
                append(mSeconds[effect.mDuration != 1]);
            }
            if (range && effect.mRange < mRanges.size() && !mRanges[effect.mRange].empty())
            {
                append(mOn);
                append(mRanges[effect.mRange]);
            }
            return text;
        }
    };

    EffectLabels effectSettings(const MWWorld::ESMStore& store);
    std::shared_ptr<const EffectLabels> effectLabels(MWBase::World& world);
}
