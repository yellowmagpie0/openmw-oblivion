#pragma once

#include <components/esm4/ability.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/misc/strings/lower.hpp>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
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
        std::optional<std::uint64_t> mTotal;
        std::vector<ActiveSource> mSources;
    };

    inline std::string activeEffectKey(unsigned flags, const ESM4::EffectSetting* definition,
        float magnitude, float duration)
    {
        // Both the magic list and clocks from a single cast compare school,
        // the unqualified effect name, magnitude and duration. Fold ASCII
        // without rejecting or altering localized multibyte characters.
        const auto school = definition && definition->mData ? definition->mData->mSchool : 6;
        auto key = ESM4::passiveEffectComparisonKey(flags, school, {}, magnitude, duration);
        if (definition)
        {
            auto base = definition->mFullName.substr(0, 30);
            Misc::StringUtils::lowerCaseInPlace(base);
            key.insert(1, base);
        }
        return key;
    }

    inline void addActiveEffect(std::vector<ActiveEffect>& rows, const ESM4::SpellEffect& effect, unsigned flags,
        std::string_view name, std::string_view icon, std::string_view type, std::string_view source,
        const ESM4::EffectSetting* definition = nullptr)
    {
        // Script effects share a code but can have different display names.
        auto row = std::ranges::find_if(rows, [&](const ActiveEffect& entry) {
            return entry.mCode == effect.mId && entry.mActorValue == effect.mActorValue && entry.mName == name;
        });
        if (row == rows.end())
        {
            rows.push_back({ effect.mId, effect.mActorValue, std::string(name), std::string(icon), {}, {} });
            row = std::prev(rows.end());
        }
        auto key = activeEffectKey(flags, definition, effect.mMagnitude, effect.mDuration);
        auto at = std::ranges::upper_bound(row->mSources, key, {}, &ActiveSource::mKey);
        const bool newFirst = !row->mSources.empty() && at == row->mSources.begin();
        auto& line = row->mSources.insert(at, { std::move(key), std::string(type) })->mText;
        // Stock scrolls can have an unnamed ENCH. Keep the source label
        // and separator without substituting the name of the scroll.
        if (!line.empty())
            line += ": ";
        line += source;
        if (line.empty())
            line = name;
        // Wisp Core can restore zero points for a second. The numeric
        // column and source still show zero. Night-Eye leaves both blank.
        if (!(flags & ESM4::EffectProfile::NoMagnitude) && !effect.mScriptEffect)
        {
            row->mTotal = row->mTotal.value_or(0) + effect.mMagnitude;
            line += " (" + std::to_string(effect.mMagnitude) + ")";
        }
        // The stable row sort follows each row's first *sorted* source.
        // A smaller dose can replace that source after other attributes
        // from the same drink have already been inserted.
        if (newFirst)
            std::rotate(row, std::next(row), rows.end());
    }

    inline void sortActiveEffects(std::vector<ActiveEffect>& rows)
    {
        // Retain insertion order for equal quantities, including the
        // different attributes of a single power.
        std::ranges::stable_sort(rows, {}, [](const auto& row) -> const std::string& {
            return row.mSources.front().mKey;
        });
    }
}
