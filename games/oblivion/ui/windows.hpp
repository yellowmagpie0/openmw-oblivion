#ifndef OPENMW_OBLIVION_UI_WINDOWS_H
#define OPENMW_OBLIVION_UI_WINDOWS_H

#include <components/vfs/pathutil.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace MWGui { class WindowManager; struct ContainerRules; struct PresentationRules; struct TradeRules; struct DialogueRules; struct ConsoleRules; }
namespace ESM { class RefId; struct FormKey; }
namespace MWWorld { class ConstPtr; class ESMStore; class World; }
namespace MWBase { class WindowManager; }
namespace ESM4 { struct Quest; struct RuntimeQuestJournalStage; struct Skill; struct Spell; }

namespace Oblivion
{
    inline constexpr VFS::Path::NormalizedView sItemFrameFallback("textures/menus/inventory/inv_hilite_equipped.dds");
    const MWGui::TradeRules& tradeRules();
    const MWGui::PresentationRules& presentationRules();
    const MWGui::ContainerRules& containerRules();
    const MWGui::ConsoleRules& consoleRules();
    const MWGui::DialogueRules& dialogueRules();
    std::optional<bool> queryMenuMode(MWBase::WindowManager& windows, int menu);
    std::string actionBindingName(int action, bool controller);
    void expandActionNames(std::string& body);
    void notifySkillChange(const ESM4::Skill& skill, int before, int after, int nextLevel = 0);
    void notifyItemChange(const MWWorld::ConstPtr& item, int delta);
    void notifySpellAdded(const MWWorld::ESMStore& store, const ESM4::Spell& spell);
    void notifyUsedKey(const MWWorld::ESMStore& store, const ESM::RefId& key, bool door);
    void notifySneakAttack(float multiplier);
    std::string resistedWeaponMessage(const MWWorld::ESMStore& store);
    void notifyEmpty(const MWWorld::ESMStore& store, std::string_view name, bool harvest);
    std::string pickpocketRefusal(const MWWorld::ESMStore& store, std::string_view name);
    std::string unavailableItem(std::string_view name);
    std::string spellRequirement(MWWorld::World& world, const ESM::FormKey& key, std::string_view name);
    void notifyMagicCost(const MWWorld::ESMStore& store, float available, float cost);
    void notifySkillRequired(const MWWorld::ESMStore& store, unsigned skill, int current, unsigned required);
    void notifyMagicka(const MWWorld::ESMStore& store, float current, float maximum, bool restored);
    void notifyPowerUsed(const MWWorld::ESMStore& store, std::string_view power);
    void notifySilenced(const MWWorld::ESMStore& store);
    void showSubtitle(std::string_view text, double duration, bool fromMenu);
    enum class SleepingActorChoice { Feed, Activate, Cancel };
    SleepingActorChoice chooseSleepingActorAction(const MWWorld::ESMStore& store, bool sneak);
    bool confirmPrisonSentence(const MWWorld::ESMStore& store, int hours);
    void notifyPrisonPenalties(const MWWorld::ESMStore& store, const std::map<std::uint8_t, int>& losses);
    void notifyQuest(MWWorld::World& world, const ESM4::Quest& quest,
        const ESM4::RuntimeQuestJournalStage& update, bool first, bool finished);
    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows);
}

#endif
