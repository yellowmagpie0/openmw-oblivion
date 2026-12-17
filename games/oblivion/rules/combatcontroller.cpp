#include "combatcontroller.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace ESM4
{
    namespace
    {
        void validate(const CombatControllerTarget& entry)
        {
            if (entry.mTarget.isNull() || !std::isfinite(entry.mValue0C) || !std::isfinite(entry.mValue10))
                throw std::invalid_argument("invalid native combat-controller target");
        }
    }

    float combatControllerDistance(const std::array<float, 3>& source, const std::array<float, 3>& target)
    {
        float squared = 0.f;
        for (std::size_t i = 0; i < source.size(); ++i)
        {
            if (!std::isfinite(source[i]) || !std::isfinite(target[i]))
                throw std::invalid_argument("nonfinite native combat-controller position");
            const float difference = target[i] - source[i];
            squared += difference * difference;
        }
        return std::sqrt(squared);
    }

    bool admitsCombatControllerTarget(const ESM::FormKey& owner, const ESM::FormKey& target,
        const ESM::FormKey& targetCommandSource, std::int32_t speed, float naturalReach, float distance)
    {
        if (owner.isNull())
            throw std::invalid_argument("null native combat-controller owner");
        if (target.isNull() || target == owner || targetCommandSource == owner)
            return false;
        if (speed != 0)
            return true;
        if (!std::isfinite(naturalReach) || !std::isfinite(distance) || distance < 0)
            throw std::invalid_argument("invalid native combat-controller geometry");
        const float extension = naturalReach * .25f;
        return static_cast<double>(distance) <= static_cast<double>(naturalReach) + extension;
    }

    CombatControllerTargets::CombatControllerTargets(std::vector<CombatControllerTarget> entries)
        : mEntries(std::move(entries))
    {
        std::set<ESM::FormKey> seen;
        for (std::size_t i = 0; i < mEntries.size(); ++i)
        {
            validate(mEntries[i]);
            if (!seen.insert(mEntries[i].mTarget).second
                || (i != 0 && mEntries[i - 1].mPriority < mEntries[i].mPriority))
                throw std::invalid_argument("invalid native combat-controller target order");
        }
    }

    bool CombatControllerTargets::contains(const ESM::FormKey& target) const
    {
        return std::ranges::find(mEntries, target, &CombatControllerTarget::mTarget) != mEntries.end();
    }

    ESM::FormKey CombatControllerTargets::first() const
    {
        return mEntries.empty() ? ESM::FormKey{} : mEntries.front().mTarget;
    }

    bool CombatControllerTargets::add(const CombatControllerTarget& entry)
    {
        if (entry.mTarget.isNull() || contains(entry.mTarget))
            return false;
        validate(entry);
        const auto position = std::ranges::find_if(mEntries,
            [&](const CombatControllerTarget& other) { return other.mPriority <= entry.mPriority; });
        mEntries.insert(position, entry);
        return true;
    }

    bool CombatControllerTargets::remove(const ESM::FormKey& target)
    {
        const auto found = std::ranges::find(mEntries, target, &CombatControllerTarget::mTarget);
        if (found == mEntries.end())
            return false;
        mEntries.erase(found);
        return true;
    }

    std::optional<std::int32_t> CombatControllerTargets::nextScriptPriority() const
    {
        if (mEntries.empty())
            return std::nullopt;
        // The bonus wraps at the signed integer boundary.
        return std::bit_cast<std::int32_t>(std::bit_cast<std::uint32_t>(mEntries.front().mPriority) + 20u);
    }

    bool CombatControllerTargets::applyScriptPriority(const ESM::FormKey& target, std::int32_t priority)
    {
        const auto found = std::ranges::find(mEntries, target, &CombatControllerTarget::mTarget);
        if (found == mEntries.end())
            return false;
        if (mEntries.size() == 1)
        {
            // A marked entry bypasses single-target selection.
            if (found->mMarker != 0)
                return false;
            found->mPriority = priority;
            found->mMarker = 1;
            return true;
        }
        if (found->mPriority == priority)
            return false;
        auto next = mEntries;
        next[static_cast<std::size_t>(found - mEntries.begin())].mPriority = priority;
        // Shell sort can reorder tied targets, affecting which target wins.
        std::size_t gap = 1;
        while (gap <= (next.size() - 1) / 9)
            gap = gap * 3 + 1;
        for (; gap != 0; gap /= 3)
            for (std::size_t i = gap; i < next.size(); ++i)
            {
                auto entry = std::move(next[i]);
                std::size_t position = i;
                while (position >= gap && entry.mPriority > next[position - gap].mPriority)
                {
                    next[position] = std::move(next[position - gap]);
                    position -= gap;
                }
                next[position] = std::move(entry);
            }
        mEntries.swap(next);
        return true;
    }
}
