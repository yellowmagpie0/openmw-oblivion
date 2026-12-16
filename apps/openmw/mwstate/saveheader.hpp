#ifndef OPENMW_MWSTATE_SAVEHEADER_H
#define OPENMW_MWSTATE_SAVEHEADER_H

#include <optional>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/savedgame.hpp>

namespace MWState
{
    struct SaveHeader
    {
        ESM::SavedGame mProfile;
        std::optional<ESM::ESM_Context> mExtension;
    };

    // Check all record boundaries before touching live state. Leave the
    // reader at its original position on success and on failure.
    SaveHeader inspectSave(ESM::ESMReader& reader, ESM::GameProfile activeProfile);
}

#endif
