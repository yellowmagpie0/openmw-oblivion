#include "archives.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <set>

#include <components/debug/debuglog.hpp>
#include <components/misc/strings/algorithm.hpp>

namespace Oblivion
{
    std::span<const std::string_view> getDefaultArchives(ESM::GameProfile profile)
    {
        static constexpr std::array<std::string_view, 0> noArchives{};
        static constexpr std::array<std::string_view, 6> oblivionArchives{
            "Oblivion - Meshes.bsa",
            "Oblivion - Textures - Compressed.bsa",
            "Oblivion - Misc.bsa",
            "Oblivion - Sounds.bsa",
            "Oblivion - Voices1.bsa",
            "Oblivion - Voices2.bsa",
        };
        return profile == ESM::GameProfile::Oblivion ? std::span<const std::string_view>(oblivionArchives)
                                                     : std::span<const std::string_view>(noArchives);
    }

    std::vector<std::string> discoverDefaultArchives(ESM::GameProfile profile, const Files::Collections& collections,
        const std::vector<std::string>& contentFiles)
    {
        std::vector<std::string> archives;
        const auto defaults = getDefaultArchives(profile);
        if (defaults.empty() && profile != ESM::GameProfile::Oblivion)
            return archives;

        const auto& installed = collections.getCollection("bsa");
        std::set<std::string, Misc::StringUtils::CiComp> seen;
        const auto append = [&](std::string_view name) {
            if (seen.emplace(name).second)
                archives.emplace_back(name);
        };
        // The expanded Oblivion.esm owns the Isles quests, inventory and
        // dialogue. The official DLCShiveringIsles.esp is just an archive
        // loader. Supply its stock files at lowest priority when playing
        // the master alone. An enabled plugin keeps its normal load order.
        const auto enabled = [&](std::string_view name) {
            return std::ranges::any_of(contentFiles, [&](const auto& file) {
                return Misc::StringUtils::ciEqual(file, name);
            });
        };
        if (profile == ESM::GameProfile::Oblivion && enabled("Oblivion.esm") && !enabled("DLCShiveringIsles.esp"))
        {
            for (const auto name : { "DLCShiveringIsles - Meshes.bsa", "DLCShiveringIsles - Textures.bsa",
                     "DLCShiveringIsles - Sounds.bsa", "DLCShiveringIsles - Voices.bsa" })
                if (installed.doesExist(name))
                    append(name);
        }
        for (const auto name : defaults)
        {
            if (installed.doesExist(name))
                append(name);
            else
                Log(Debug::Warning) << "Default " << ESM::toString(profile) << " archive is unavailable: " << name;
        }

        if (profile == ESM::GameProfile::Oblivion)
        {
            for (const auto& plugin : contentFiles)
            {
                if (!Misc::StringUtils::ciEndsWith(plugin, ".esp") && !Misc::StringUtils::ciEndsWith(plugin, ".esm"))
                    continue;
                const std::string stem = plugin.substr(0, plugin.size() - 4);
                const std::string namesake = stem + ".bsa";
                if (installed.doesExist(namesake))
                    append(namesake);

                // MultiDirCollection iterates in case-insensitive filename order.
                const std::string prefix = stem + " - ";
                for (const auto& [name, path] : installed)
                    if (name.size() > prefix.size() + 4 && Misc::StringUtils::ciStartsWith(name, prefix)
                        && std::filesystem::is_regular_file(path))
                        append(name);
            }
        }
        return archives;
    }
}
