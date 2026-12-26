#pragma once

#include "inventorymechanics.hpp"

#include <cmath>
#include <stdexcept>

namespace ESM4
{
    inline constexpr char TrainingCountKey[] = "pc_training_count";
    inline constexpr int LessonsPerLevel = 5;

    inline int lessonsTaken(const RuntimePlayerState& player)
    {
        const auto it = player.mActorValues.find(TrainingCountKey);
        if (it == player.mActorValues.end())
            return 0;
        const double value = it->second;
        if (!std::isfinite(value) || std::trunc(value) != value || value < 0 || value > LessonsPerLevel)
            throw std::invalid_argument("Invalid TES4 Player lessons this level");
        return static_cast<int>(value);
    }

    struct TrainingOffer
    {
        unsigned mSkill;
        int mMaximum;
        int mBase;
        int mLessons;
        int mGold;

        int price() const { return trainingCost(mBase); }
        bool available() const
        {
            return mBase < mMaximum && mLessons < LessonsPerLevel && price() > 0 && price() <= mGold;
        }
        bool operator==(const TrainingOffer&) const = default;
    };
}
