#pragma once

#include <components/esm/gameprofile.hpp>
#include <string_view>

namespace Files { class Collections; }

namespace MWWorld
{
    class World;
    class ESMStore;

    struct NewGameRules
    {
        void (*mBegin)(World&, bool bypass) = nullptr;
        void (*mBeforeRender)(World&) = nullptr;
        bool (*mStartAtReference)(World&, std::string_view) = nullptr;
        void (*mDefaultStart)(World&) = nullptr;
        void (*mAfterPlacement)(World&) = nullptr;
        std::string_view mIntro;
    };

    // Invoked only by loadData, on its loading thread. Services that depend on
    // validated definitions must wait until after the player record is moved.
    struct ContentSetup
    {
        NewGameRules mNewGame;
        ESM::GameProfile mProfile = ESM::GameProfile::Morrowind;
        void (*mBegin)(World&) = nullptr;
        void (*mAfterContent)(World&, const Files::Collections&) = nullptr;
        void (*mBeforeGlobals)(ESMStore&) = nullptr;
        void (*mAfterValidation)(World&) = nullptr;
    };
}
