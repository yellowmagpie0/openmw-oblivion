#pragma once

#include "../mwsound/constants.hpp"
#include <components/esm/attr.hpp>

#include <functional>
#include <span>
#include <string>
#include <utility>

namespace MWGui
{
    struct LevelupRules
    {
        struct Heading
        {
            std::string mIcon;
            std::string mLevel;
            std::string mDescription;
        };

        VFS::Path::NormalizedView mMusic = MWSound::triumphMusic;
        std::string mCoin = "icons\\tx_goldicon.dds";
        std::string mMultiplier = "x";
        bool mRequireAllChoices = false;
        std::pair<std::string, std::string> (*mTooltip)(const ESM::Attribute&) = nullptr;
        std::function<Heading(int)> mHeading;
        std::function<bool(std::span<const ESM::Attribute::AttributeID>)> mAdvance;
    };
}
