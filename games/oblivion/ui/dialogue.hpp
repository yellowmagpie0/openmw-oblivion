#pragma once

#include <memory>

namespace Compiler { class Extensions; }
namespace Translation { class Storage; }
namespace MWDialogue { class DialogueManager; }

namespace Oblivion
{
    std::unique_ptr<MWDialogue::DialogueManager> createDialogueManager(
        const Compiler::Extensions& extensions, Translation::Storage& translation);
}
