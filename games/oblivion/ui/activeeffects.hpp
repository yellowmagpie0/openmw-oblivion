#pragma once

#include <components/esm4/ability.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Oblivion::Ui
{
    // The active list inserts attribute or skill variants at the front
    // of each group in a source. Spell descriptions retain EFIT order.
    inline void orderActiveEffects(std::span<ESM4::SpellEffect> effects)
    {
        while (!effects.empty())
        {
            auto end = std::ranges::find_if(effects, [&](const auto& next) {
                return next.mId != effects.front().mId;
            });
            const auto size = end - effects.begin();
            if (size > 1 && !effects.front().mScriptEffect)
                std::reverse(effects.begin(), end);
            effects = effects.subspan(size);
        }
    }

    // The list shows the combined change to one actor value. The popup
    // retains one line per application, even for two identical potions.
    struct ActiveSource
    {
        std::string mKey;
        std::string mText;
    };

    struct ActiveEffect
    {
        std::uint32_t mCode;
        std::uint32_t mActorValue;
        std::string mName;
        std::string mIcon;
        std::uint64_t mTotal;
        std::vector<ActiveSource> mSources;
    };

    inline void addActiveEffect(std::vector<ActiveEffect>& rows, const ESM4::SpellEffect& effect, unsigned flags,
        std::string_view name, std::string_view icon, std::string_view type, std::string_view source)
    {
        // Script effects share a code but can have different display names.
        auto row = std::ranges::find_if(rows, [&](const ActiveEffect& entry) {
            return entry.mCode == effect.mId && entry.mActorValue == effect.mActorValue && entry.mName == name;
        });
        if (row == rows.end())
        {
            rows.push_back({ effect.mId, effect.mActorValue, std::string(name), std::string(icon), 0, {} });
            row = std::prev(rows.end());
        }
        // The school and effect name are shared by the row. Compare only
        // the quantity part of the native key, even for localized names.
        // For instance, 10 and 30 precede 5 and 50 in this list.
        auto key = ESM4::passiveEffectComparisonKey(flags, 0, {}, effect.mMagnitude, effect.mDuration);
        auto at = std::ranges::upper_bound(row->mSources, key, {}, &ActiveSource::mKey);
        auto& line = row->mSources.insert(at, { std::move(key), std::string(type) })->mText;
        // Stock scrolls can have an unnamed ENCH. Keep the source label
        // and separator without substituting the name of the scroll.
        if (!line.empty())
            line += ": ";
        line += source;
        if (line.empty())
            line = name;
        if (effect.mMagnitude && !(flags & ESM4::EffectProfile::NoMagnitude))
        {
            row->mTotal += effect.mMagnitude;
            line += " (" + std::to_string(effect.mMagnitude) + ")";
        }
    }
}
