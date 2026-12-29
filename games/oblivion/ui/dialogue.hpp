#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace MWWorld { class Ptr; }

namespace Compiler { class Extensions; }
namespace Translation { class Storage; }
namespace MWDialogue { class DialogueManager; }

namespace Oblivion
{
    namespace Ui
    {
        void showTimedMessage(const std::string& text, float duration, bool afterResponse);
    }

    // Short responses played during menus do not replace a linked
    // conversation or change the player's available dialogue choices.
    bool playMenuResponse(const MWWorld::Ptr& speaker, std::string_view topic, bool showText = false);

    bool playMenuResponse(const MWWorld::Ptr& speaker, std::string_view topic, bool showText, std::string* subtitle);

    std::unique_ptr<MWDialogue::DialogueManager> createDialogueManager(
        const Compiler::Extensions& extensions, Translation::Storage& translation);
}
