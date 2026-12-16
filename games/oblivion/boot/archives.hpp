#ifndef OBLIVION_BOOT_ARCHIVES_H
#define OBLIVION_BOOT_ARCHIVES_H

#include <span>
#include <components/esm/gameprofile.hpp>
#include <components/files/collections.hpp>

namespace Oblivion
{
    std::span<const std::string_view> getDefaultArchives(ESM::GameProfile profile);
    std::vector<std::string> discoverDefaultArchives(ESM::GameProfile profile, const Files::Collections& collections,
        const std::vector<std::string>& contentFiles);
}

#endif
