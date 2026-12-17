#include "hotkeys.hpp"

#include <algorithm>

namespace Oblivion
{
    MWGui::KeySync reconcileHotkeys(const std::optional<InventoryHotkeys>& native, ESM::QuickKeys& keys)
    {
        if (!native)
            return MWGui::KeySync::Unavailable;
        const auto original = keys.mKeys;
        keys.mKeys.resize(QuickKeyCount, {ESM::QuickKeys::Type::Unassigned, {}});
        const auto isItem = [](ESM::QuickKeys::Type type) {
            return type == ESM::QuickKeys::Type::Item || type == ESM::QuickKeys::Type::MagicItem;
        };
        for (std::size_t i = 0; i < keys.mKeys.size(); ++i)
        {
            auto& key = keys.mKeys[i];
            if (i >= native->size() || (*native)[i].empty())
            {
                if (isItem(key.mType))
                    key = {ESM::QuickKeys::Type::Unassigned, {}};
                continue;
            }
            if (isItem(key.mType) && key.mId == (*native)[i])
                continue;
            const auto previous = std::find_if(original.begin(), original.end(), [&](const auto& candidate) {
                return isItem(candidate.mType) && candidate.mId == (*native)[i];
            });
            key = {previous == original.end() ? ESM::QuickKeys::Type::Item : previous->mType, (*native)[i]};
        }
        if (keys.mKeys.size() != original.size())
            return MWGui::KeySync::Changed;
        for (std::size_t i = 0; i < original.size(); ++i)
            if (keys.mKeys[i].mType != original[i].mType || keys.mKeys[i].mId != original[i].mId)
                return MWGui::KeySync::Changed;
        return MWGui::KeySync::Unchanged;
    }
}
