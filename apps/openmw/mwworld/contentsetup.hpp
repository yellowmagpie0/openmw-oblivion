#pragma once

#include <components/esm/gameprofile.hpp>

namespace Files { class Collections; }

namespace MWWorld
{
    class World;
    class ESMStore;

    // Invoked only by loadData, on its loading thread. Services that depend on
    // validated definitions must wait until after the player record is moved.
    struct ContentSetup
    {
        ESM::GameProfile mProfile = ESM::GameProfile::Morrowind;
        void (*mBegin)(World&) = nullptr;
        void (*mAfterContent)(World&, const Files::Collections&) = nullptr;
        void (*mBeforeGlobals)(ESMStore&) = nullptr;
        void (*mAfterValidation)(World&) = nullptr;
    };
}
