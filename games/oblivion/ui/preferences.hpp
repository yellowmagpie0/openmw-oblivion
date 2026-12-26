#pragma once

#include <apps/openmw/mwgui/presentationrules.hpp>
#include <components/settings/values.hpp>
#include <components/settings/settings.hpp>

namespace Oblivion::Ui
{
    inline std::string_view savePreference(MWGui::SaveEvent type)
    {
        switch (type)
        {
            case MWGui::SaveEvent::Sleep: return "save on rest";
            case MWGui::SaveEvent::Wait: return "save on wait";
            case MWGui::SaveEvent::Travel: return "save on travel";
        }
        return {};
    }

    inline bool autosaveEnabled(MWGui::SaveEvent type)
    {
        return Settings::Manager::getOrDefault<bool>(savePreference(type), "Oblivion", Settings::saves().mAutosave.get());
    }

    inline bool dialogueSubtitles()
    {
        return Settings::Manager::getOrDefault<bool>("dialogue subtitles", "Oblivion", true);
    }
}
