#pragma once

#include "npcstats.hpp"

namespace MWMechanics
{
    // Publish prevalidated values without invoking legacy mutation callbacks.
    // Resolve map slots before publication. The commit path only copies scalars.
    class StatProjection
    {
    public:
        struct Life
        {
            std::optional<bool> mNativeDead;
            bool mDead;
            bool mEssentialUnconscious;
            bool mDeathAnimationFinished;
            bool mKnockdown;
            bool mKnockdownOneFrame;
            bool mKnockdownOverOneFrame;
        };

        static Life life(const CreatureStats& target) noexcept
        {
            return { target.mNativeDead, target.mDead, target.mNativeEssentialUnconscious,
                target.mDeathAnimationFinished, target.mKnockdown, target.mKnockdownOneFrame,
                target.mKnockdownOverOneFrame };
        }

        static void publish(CreatureStats& target, const Life& life) noexcept
        {
            target.mNativeDead = life.mNativeDead;
            target.mDead = life.mDead;
            target.mNativeEssentialUnconscious = life.mEssentialUnconscious;
            target.mDeathAnimationFinished = life.mDeathAnimationFinished;
            target.mKnockdown = life.mKnockdown;
            target.mKnockdownOneFrame = life.mKnockdownOneFrame;
            target.mKnockdownOverOneFrame = life.mKnockdownOverOneFrame;
        }

        static AttributeValue& attribute(CreatureStats& target, const ESM::RefId& id)
        {
            return target.mAttributes.at(id);
        }

        static AttributeValue& skill(NpcStats& target, const ESM::RefId& id)
        {
            return target.mSkills.at(id);
        }

        static void publish(AttributeValue& target, const AttributeValue& value) noexcept
        {
            target.mBase = value.mBase;
            target.mModifier = value.mModifier;
            target.mDamage = value.mDamage;
            target.mNativeCurrent = value.mNativeCurrent;
        }

        static void publish(CreatureStats& target, const std::array<DynamicStat<float>, 3>& values,
            const std::optional<std::array<Stat<int>, 4>>& aiSettings, std::optional<bool> paralyzed) noexcept
        {
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                target.mDynamic[i].mStatic = values[i].mStatic;
                target.mDynamic[i].mCurrent = values[i].mCurrent;
                target.mDynamic[i].mNativeModified = values[i].mNativeModified;
            }
            if (aiSettings)
                for (std::size_t i = 0; i < aiSettings->size(); ++i)
                    target.mAiSettings[i] = (*aiSettings)[i];
            if (paralyzed)
                target.mNativeParalyzed = *paralyzed;
        }

        static void bounty(NpcStats& target, std::optional<int> value) noexcept { target.mNativeBounty = value; }
        static void reputation(NpcStats& target, std::optional<int> value) noexcept { target.mNativeReputation = value; }
    };
}
