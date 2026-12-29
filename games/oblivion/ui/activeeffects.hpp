#pragma once

#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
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
    struct ActiveEffect
    {
        std::uint32_t mCode;
        std::uint32_t mActorValue;
        std::string mName;
        std::string mIcon;
        std::uint64_t mTotal;
        std::vector<std::string> mSources;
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
        std::string& line = row->mSources.emplace_back(type);
        if (!source.empty())
        {
            if (!line.empty())
                line += ": ";
            line += source;
        }
        if (line.empty())
            line = name;
        if (effect.mMagnitude && !(flags & ESM4::EffectProfile::NoMagnitude))
        {
            row->mTotal += effect.mMagnitude;
            line += " (" + std::to_string(effect.mMagnitude) + ")";
        }
    }
}
