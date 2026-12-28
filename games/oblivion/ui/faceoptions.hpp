#pragma once

#include <games/oblivion/rules/facegen.hpp>

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace Oblivion::Ui
{
    struct FaceAxis
    {
        int mGroup;
        const ESM4::FaceGenControl* mControl;
    };

    struct FaceSection
    {
        std::string_view mName;
        std::vector<FaceAxis> mAxes;
    };

    // Keep the labels and coefficients together. A control name may occur
    // more than once, with different weights. The section labels are words
    // from the installed CTL. Unknown control families remain editable.
    inline std::vector<FaceSection> faceSections(const ESM4::FaceGenControls& controls, bool tone)
    {
        using namespace std::string_view_literals;
        static constexpr std::array order{ "Face"sv, "Brow"sv, "Cheeks"sv, "Chin"sv, "Eyes"sv, "Forehead"sv,
            "Jaw"sv, "Mouth"sv, "Nose"sv };
        static constexpr std::array colourOrder{ "Skin"sv, "Beard"sv, "Eyes"sv, "Eyebrows"sv, "Lips"sv, "Nose"sv };
        const auto family = [tone](std::string_view word) -> std::string_view {
            if (tone)
            {
                if (word == "Cheek")
                    return "Skin";
                if (word == "Eye" || word == "Eyelids" || word == "Eyeliner" || word == "Eyeshadow")
                    return "Eyes";
                if (word == "Lipstick")
                    return "Lips";
                if (word == "Nares" || word == "Naso")
                    return "Nose";
            }
            else
            {
                if (word == "Cheekbones")
                    return "Cheeks";
                if (word == "Jawline")
                    return "Jaw";
                if (word == "Temples")
                    return "Forehead";
                if (word == "Nostrils")
                    return "Nose";
            }
            return word;
        };
        const auto prefix = [](std::string_view name) { return name.substr(0, name.find_first_of(" -")); };
        const auto rank = [tone](std::string_view name) {
            if (tone)
                return std::ranges::find(colourOrder, name) - colourOrder.begin();
            return std::ranges::find(order, name) - order.begin();
        };
        std::vector<FaceSection> sections;
        for (int group = tone ? 2 : 0; group < (tone ? 3 : 2); ++group)
            for (const auto& control : controls.mGroups[group])
            {
                const auto word = prefix(control.mName);
                if (word.empty())
                    continue;
                const auto key = family(word);
                auto it = std::ranges::find_if(sections, [&](const auto& section) { return family(section.mName) == key; });
                if (it == sections.end())
                    it = sections.insert(it, { word, {} });
                if (word == key)
                    it->mName = word;
                it->mAxes.push_back({ group, &control });
            }
        std::ranges::stable_sort(sections, {}, [&](const auto& section) { return rank(family(section.mName)); });
        if (tone && !sections.empty() && sections.front().mName == "Skin")
        {
            // Group the blush control with the other skin adjustments.
            std::ranges::stable_partition(sections.front().mAxes,
                [](const auto& axis) { return axis.mControl->mName.starts_with("Skin "); });
        }
        return sections;
    }
}
