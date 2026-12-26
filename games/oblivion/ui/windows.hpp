#ifndef OPENMW_OBLIVION_UI_WINDOWS_H
#define OPENMW_OBLIVION_UI_WINDOWS_H

#include <components/vfs/pathutil.hpp>

namespace MWGui { class WindowManager; struct ContainerRules; struct PresentationRules; struct TradeRules; struct DialogueRules; struct ConsoleRules; }
namespace MWWorld { class World; }
namespace ESM4 { struct Quest; struct RuntimeQuestJournalStage; }

namespace Oblivion
{
    inline constexpr VFS::Path::NormalizedView sItemFrameFallback("textures/menus/inventory/inv_hilite_equipped.dds");
    const MWGui::TradeRules& tradeRules();
    const MWGui::PresentationRules& presentationRules();
    const MWGui::ContainerRules& containerRules();
    const MWGui::ConsoleRules& consoleRules();
    const MWGui::DialogueRules& dialogueRules();
    void expandActionNames(std::string& body);
    void notifyQuest(MWWorld::World& world, const ESM4::Quest& quest,
        const ESM4::RuntimeQuestJournalStage& update, bool first, bool finished);
    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows);
}

#endif
