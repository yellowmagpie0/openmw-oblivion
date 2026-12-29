#include <components/esm3/loadspel.hpp>
#include <components/esm3/loadalch.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/enchanting.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/esm4/loadslgm.hpp>

#include <cmath>
#include <format>
#include <initializer_list>
#include "windows.hpp"
#include "calendartext.hpp"
#include "effectpopup.hpp"
#include "questtext.hpp"
#include "recordlabels.hpp"
#include "characterdata.hpp"
#include "tilemenu.hpp"
#include "../audio/menusound.hpp"
#include "../audio/music.hpp"
#include "hotkeys.hpp"
#include "questjournal.hpp"
#include "oblivionlockpick.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <components/debug/debuglog.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/vfs/manager.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwgui/gameplayermenu.hpp>
#include <apps/openmw/mwgui/windowmanagerimp.hpp>
#include <games/oblivion/rules/scriptqueries.hpp>
#include <games/oblivion/rules/water.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadspel.hpp>

namespace Oblivion
{
    namespace
    {
        std::string noticeIcon(VFS::Path::NormalizedView original)
        {
            if (original.empty())
                return {};
            const auto& vfs = *MWBase::Environment::get().getResourceSystem()->getVFS();
            const auto path = Misc::ResourceHelpers::correctIconPath(original, vfs);
            if (!vfs.exists(path))
                return {};
            return std::string(path.value());
        }

        // Projected items can still request the shared tooltip tags, for
        // example under the console cursor. Resolve both spellings from
        // the same winning setting or installed text.
        void itemLabels(MWGui::WindowManager::MenuLabels& labels, const Ui::RecordLabels& words)
        {
            const auto add = [&](std::string_view name, std::string fallback, std::string_view setting = {}) {
                const auto key = setting.empty() ? "s" + std::string(name) : std::string(setting);
                auto label = Ui::textSetting(words.mStore, key);
                if (label.empty())
                    label = std::move(fallback);
                labels.emplace(key, label);
                labels.emplace("Interface:" + std::string(name), std::move(label));
            };
            add("Weight", words.hint(0xc7595, "weight"));
            add("Value", words.book(0x78563, "value"));
            add("Condition", words.hint(0x6ab18, "condition"));
            add("ArmorRating", words.hint(0xc759d, "armor"));
            add("Light", words.hint(0x6ab20, "light"));
            add("Medium", words.book(0x2440b, "medium"));
            add("Heavy", words.hint(0x6aafc, "heavy"));
            add("Type", words.book(0x24580, "type"));
            add("Attack", words.hint(0xc75ab, "attack"));
            add("Chop", words.book(0x24559, "chop"));
            add("Slash", words.book(0x243e8, "slash"));
            add("Thrust", words.book(0x24573, "thrust"));
            add("Range", words.book(0x73a63, "range"));
            add("Feet", words.book(0xbf1cf, "feet"));
            add("Speed", words.hint(0x6ab28, "speed"), "sAttributeSpeed");
            const auto one = words.hint(0x7b475, "one");
            const auto twoHanded = words.book(0x2456a, "two-handed");
            const auto dash = twoHanded.find('-');
            add("OneHanded", !one.empty() && dash != std::string::npos ? one + twoHanded.substr(dash) : std::string{});
            add("TwoHanded", twoHanded);
        }

        // These prompts are absent from the stock string table. Assemble
        // them only when every phrase is available in the installed records.
        void promptLabels(MWGui::WindowManager::MenuLabels& labels, const Ui::RecordLabels& words, const Ui::TileMenu& menu)
        {
            const auto add = [&](const char* key, std::initializer_list<std::string> parts, bool sentence) {
                std::string result;
                for (const auto& part : parts)
                {
                    if (part.empty())
                        return;
                    if (result.empty())
                        result = part;
                    else
                        result += " " + Misc::StringUtils::lowerCase(part);
                }
                if (sentence)
                    result += '.';
                labels.emplace(key, std::move(result));
            };
            const auto question = words.book(0x243fb, "Do you want to");
            const auto wait = Ui::textSetting(words.mStore, "sNoWaitUnderWater");
            // The PC master ships the damage suffix but lacks the opening phrase.
            const auto sneak = Ui::textSetting(words.mStore, "sSuccessfulSneakAttackStart");
            if (sneak.empty())
                add("Interface:SneakAttack", { words.book(0x24546, "sneak attack"),
                    Ui::recordWord(menu.string("_septimsfor"), "for") }, false);
            else
                labels.emplace("Interface:SneakAttack", sneak);
            labels.emplace("Interface:SneakDamage", Ui::textSetting(words.mStore, "sSuccessfulSneakAttackEnd"));
            if (auto empty = Ui::textSetting(words.mStore, "sNoCharge"); !empty.empty())
                labels.emplace("Interface:NoCharge", std::move(empty));
            else
                add("Interface:NoCharge", { words.hint(0x552c8, "the"), words.book(0x78563, "enchanted item"),
                    words.hint(0x6aaf0, "does not have"), words.book(0x831b1, "enough"),
                    Ui::recordWord(Ui::textSetting(words.mStore, "sVarlaStoneMessage"), "charge") }, true);
            add("Interface:HorseStabled", { words.book(0x6b5d5, "your horse"), words.reply(0x45d2c, "is"),
                words.book(0x7f3e7, "outside the"), words.reply(0x1e8a7, "city gate") }, true);
            add("Interface:PickpocketPlacement", { words.book(0x24535, "You cannot"),
                words.hint(0x18ad26, "place"), words.hint(0xcad14, "items"), words.hint(0x5259f, "in a"),
                words.book(0x7f3e7, "container"), Ui::recordWord(wait, "while"),
                words.book(0x982ef, "pickpocketing") }, true);
            // The PC master only ships the unequip suffix. Preserve the
            // installed wording and substitute the verb from a book when
            // both the original word and the replacement are available.
            const auto removed = Ui::textSetting(words.mStore, "sUnequipItemOnPlayer");
            if (!removed.empty())
                labels.emplace("Interface:UnequipItemOnPlayer", removed);
            auto equipped = Ui::textSetting(words.mStore, "sEquipItemOnPlayer");
            if (equipped.empty())
            {
                const auto verb = words.book(0x552c9, "equipped");
                const auto original = Ui::recordWord(removed, "unequipped");
                if (!original.empty() && !verb.empty())
                {
                    equipped = removed;
                    equipped.replace(Misc::StringUtils::ciFind(removed, original), original.size(),
                        Misc::StringUtils::lowerCase(verb));
                }
            }
            if (!equipped.empty())
                labels.emplace("Interface:EquipItemOnPlayer", std::move(equipped));
            // Shared weapon and armor validation returns these two tags.
            // Honor a plugin's direct override before using the PC data.
            if (Ui::textSetting(words.mStore, "sCantEquipWeapWarning").empty())
            {
                const auto attack = Ui::textSetting(words.mStore, "sAnimationCanNotEquipWeapon");
                labels.emplace("sCantEquipWeapWarning", attack.empty() ? menu.string("_warning") : attack);
            }
            if (Ui::textSetting(words.mStore, "sInventoryMessage1").empty())
            {
                add("sInventoryMessage1", { words.reply(0x3d083, "this item"), words.book(0x22b07, "is broken") }, true);
                labels.try_emplace("sInventoryMessage1", menu.string("_warning"));
            }
            // The shared drop, trade and container paths use this tag.
            // Supply it here before the general interface translation.
            add("Interface:QuestItemRemovalDenied", { Ui::recordWord(wait, "You cannot"), menu.string("_remove"),
                Ui::recordWord(menu.string("_questadded"), "quest"), words.hint(0xcad14, "items"),
                words.hint(0xc75a0, "from"), Ui::recordWord(Ui::textSetting(words.mStore, "sSoulGemTooSmall"),
                    "your inventory") }, true);
            labels.try_emplace("Interface:QuestItemRemovalDenied", menu.string("_warning"));
            add("Interface:PotionLimit", { Ui::recordWord(wait, "You cannot"), words.hint(0x5258b, "drink"),
                words.book(0x823a1, "any more"), words.book(0x6a801, "potions"), words.book(0xc55df, "right now") }, true);
            const auto trespass = words.book(0x24531, "trespassing");
            add("Interface:WaitTrespass", { Ui::recordWord(wait, "You cannot wait while"), trespass }, true);
            if (Ui::textSetting(words.mStore, "sNoWaitWhileFalling").empty())
                add("sNoWaitWhileFalling", { Ui::recordWord(wait, "You cannot wait while"),
                    words.book(0x24562, "in the air") }, true);
            add("Interface:SleepTrespass", { Ui::recordWord(Ui::textSetting(words.mStore, "sNoSleepInOwnedBed"),
                "You cannot sleep"), Ui::recordWord(wait, "while"), trespass }, true);
            // The map supplies the command but the two marker questions
            // are absent from the master. Keep the XML command as fallback.
            const auto marker = menu.string("_setmarker");
            const auto markerNoun = Ui::recordWord(marker, "Marker");
            const auto your = words.hint(0xc853f, "Your");
            const auto passive = words.book(0x73a6a, "is being");
            const auto drained = words.hint(0x552c3, "drained");
            if (!your.empty() && !passive.empty() && !drained.empty())
                for (std::size_t i = 0; i < Ui::sAttributeNames.size(); ++i)
                {
                    const auto name = menu.string("_" + std::string(Ui::sAttributeNames[i]));
                    if (!name.empty())
                        labels.emplace("Interface:DrainAttribute" + std::to_string(i),
                            your + " " + name + " " + Misc::StringUtils::lowerCase(passive + " " + drained));
                }
            const auto move = words.book(0x24404, "move it");
            const auto leave = words.book(0x73a69, "leave it");
            const auto remove = words.book(0x24585, "remove it");
            if (!move.empty() && !leave.empty() && !remove.empty())
            {
                const auto button = [&](const char* key, const std::string& action) {
                    const auto space = action.find(' ');
                    labels.emplace(key, action.substr(0, space + 1) + Ui::recordWord(action, "it"));
                };
                button("Interface:MoveMarker", move);
                button("Interface:LeaveMarker", leave);
                button("Interface:RemoveMarker", remove);
            }
            if (!markerNoun.empty())
            {
                add("Interface:SetMarkerQuestion",
                    { question, Ui::recordWord(marker, "Set"), your, markerNoun + "?" }, false);
                if (!remove.empty())
                    add("Interface:MoveMarkerQuestion",
                        { question, menu.string("_move"), your, markerNoun, words.book(0x24408, "or"), remove + "?" }, false);
            }
            add("Interface:LevelUpTitle", { words.book(0x552c9, "You have"),
                words.book(0x2dd1, "ascended to"), menu.string("_level") }, false);
            const auto selection = words.book(0x6a7fe, "selection");
            const auto plural = menu.string("_s");
            if (!selection.empty() && !plural.empty())
                add("Interface:MaxSelections", { words.book(0x552c9, "You have already"),
                    words.book(0x82099, "made the"), words.book(0x820aa, "maximum"),
                    words.hint(0x18ad28, "number of"), selection + plural }, true);
            add("Interface:LevelReady", { words.book(0x8d2fe, "You should"), words.book(0x7178a, "rest and"),
                words.book(0xa2b3, "meditate on"), words.hint(0x6aac9, "what"),
                words.book(0x6a7fe, "you've learned") }, true);
            add("Interface:NoItemsToRecharge", { words.book(0x552c9, "You have no"), words.hint(0xcad14, "items"),
                words.hint(0x552c5, "that"), words.book(0x8209a, "need to be"), words.book(0x78563, "recharged") }, true);
            if (const auto* stone = words.record<ESM4::MiscItem>(0x191); stone && !stone->mFullName.empty())
            {
                // The master supplies the parallel Varla message but omits
                // both Welkynd strings. Preserve the original punctuation.
                auto message = Ui::textSetting(words.mStore, "sVarlaStoneMessage");
                const auto name = Ui::recordWord(message, "Varla Stone");
                const auto charge = Ui::recordWord(message, "enchanted items' charge");
                const auto magicka = words.hint(0xc75ac, "Magicka");
                if (!name.empty() && !charge.empty() && !magicka.empty())
                {
                    message.replace(Misc::StringUtils::ciFind(message, charge), charge.size(),
                        Misc::StringUtils::lowerCase(magicka));
                    message.replace(Misc::StringUtils::ciFind(message, name), name.size(), stone->mFullName);
                    labels.emplace("Interface:WelkyndUsed", std::move(message));
                }
                const auto because = words.hint(0xca087, "Because");
                auto attribute = words.hint(0x6aae4, "your Magicka");
                const auto at = words.book(0x1fb51, "is at");
                const auto max = words.book(0x820aa, "maximum");
                const auto article = words.hint(0x552c8, "the");
                const auto remains = words.book(0x8dcb8, "remains");
                const auto charged = words.book(0x73a60, "charged");
                if (!because.empty() && !attribute.empty() && !at.empty() && !max.empty() && !article.empty()
                    && !remains.empty() && !charged.empty())
                {
                    attribute.front() = Misc::StringUtils::toLower(attribute.front());
                    labels.emplace("Interface:WelkyndFull", std::format("{} {} {}, {} {} {}.", because, attribute,
                        Misc::StringUtils::lowerCase(at + " " + max), Misc::StringUtils::lowerCase(article),
                        stone->mFullName, Misc::StringUtils::lowerCase(remains + " " + charged)));
                }
            }
            add("Interface:RepairMagicItems", { words.book(0x6987f, "Only a"), words.reply(0x1bada, "journeyman"),
                words.hint(0x6aaf7, "armorer"), words.book(0x24559, "or higher"), words.hint(0xcad05, "may"),
                words.hint(0x6aaf7, "repair"), words.hint(0xc8973, "magic items") }, true);
            add("Interface:PoisonWeapon", { question, words.book(0x2454d, "poison the") }, false);
            add("Interface:PoisonBow", { question, words.hint(0xc75b6, "poison"), words.book(0x396b, "your next"),
                words.book(0x2453c, "shot"), words.book(0x8dccb, "with the") }, false);
            const auto poisoned = words.book(0x81f8d, "poisoned");
            add("Interface:AlreadyPoisoned", { words.book(0x8dcb9, "The current"), words.hint(0x6ab35, "weapon"),
                words.book(0x781cb, "is already"), poisoned }, true);
            add("Interface:CannotPoisonStaff", { words.book(0x71779, "Staffs"),
                Ui::recordWord(Ui::textSetting(words.mStore, "sKeyLocked"), "cannot be"), poisoned }, true);
            if (const auto* arena = words.record<ESM4::Script>(0x38b2d))
            {
                const auto first = Ui::recordWord(arena->mScript.scriptSource, "You must first");
                const auto gem = Ui::textSetting(words.mStore, "sNoSoulInGem");
                add("Interface:PoisonNoWeapon", { first,
                    Ui::recordWord(gem, "equip"), words.hint(0x6aac0, "a weapon"),
                    words.hint(0x6aade, "to poison"), Ui::recordWord(gem, "it") }, true);
                const auto soul = Ui::textSetting(words.mStore, "sNoSoul");
                add("Interface:SelectEnchantItem", { first, Ui::recordWord(soul, "select"),
                    words.hint(0x6ab18, "an item"), Ui::recordWord(soul, "to enchant") }, true);
                if (const auto* script = words.record<ESM4::Script>(0x1c10d))
                {
                    const auto namePrompt = [&](const char* key, const std::string& noun) {
                        add(key, { first, words.hint(0x5258f, "enter"), Ui::recordWord(script->mScript.scriptSource, "a valid"),
                            Ui::recordWord(menu.string("_name"), "name"), words.book(0x8dccb, "for this"), noun }, true);
                    };
                    namePrompt("Interface:NameSpell", words.hint(0xc75b4, "spell"));
                    namePrompt("Interface:NameEnchantment", words.book(0x823a1, "enchantment"));
                }
            }
            const auto addEffect = [&](const char* key, const std::string& prefix, const std::string& noun) {
                add(key, { prefix, Ui::recordWord(menu.string("_additem"), "add"), words.book(0x831b7, "at least one"),
                    words.book(0x8dcb9, "effect"), words.book(0xc55df, "in order"), words.hint(0xc75b0, "to create"),
                    noun }, true);
            };
            addEffect("Interface:AddSpellEffect", words.hint(0x6aacd, "You must"), words.book(0x98689, "a spell"));
            addEffect("Interface:AddEnchantEffect", words.book(0x71781, "You need to"), words.book(0x823a1, "an enchantment"));
            if (const auto* script = words.record<ESM4::Script>(0x366ca))
                add("Interface:NotEnoughGold", { Ui::recordWord(script->mScript.scriptSource, "You do not have"),
                    words.book(0x823a1, "enough gold") }, true);
        }
    }

    std::optional<bool> queryMenuMode(MWBase::WindowManager& windows, int menu)
    {
        using namespace ESM4::ScriptQuery;
        using namespace MWGui;
        switch (menu)
        {
            case 0: return windows.isGuiMode();
            case DialogueMenu: return windows.containsMode(GM_Dialogue);
            case PersuasionMenu: return windows.containsMode(GM_Persuasion);
            case RaceMenu: return windows.containsMode(GM_Race);
            case SleepWaitMenu: return windows.containsMode(GM_Rest);
            case LockpickMenu:
                return dynamic_cast<OblivionLockpickDialog*>(windows.getActiveControllerWindow()) != nullptr;
            case AlchemyMenu: return windows.containsMode(GM_Alchemy);
            case ClassMenu:
                return windows.containsMode(GM_Class) || windows.containsMode(GM_ClassGenerate)
                    || windows.containsMode(GM_ClassPick);
            case PlayerMenu:
            case InventoryMenu:
            case StatsMenu:
            case MagicMenu:
            case MapMenu:
            {
                // Both entry routes use the same window. Changing tabs does
                // not change the GUI mode on the stack.
                const auto mode = windows.getMode();
                if (mode != GM_Inventory && mode != GM_Journal)
                    return false;
                if (menu == PlayerMenu)
                    return true;
                for (auto* window : windows.getGuiModeWindows(mode))
                {
                    if (const auto* player = dynamic_cast<const GamePlayerMenu*>(window))
                    {
                        const auto page = player->currentPage();
                        return (menu == InventoryMenu && page == GW_Inventory)
                            || (menu == StatsMenu && page == GW_Stats)
                            || (menu == MagicMenu && page == GW_Magic)
                            || (menu == MapMenu && page == GW_Map);
                    }
                }
                return false;
            }
            default: return std::nullopt;
        }
    }

    bool confirmPrisonSentence(const MWWorld::ESMStore& store, int hours)
    {
        auto& env = MWBase::Environment::get();
        auto* windows = env.getWindowManagerOrNull();
        if (!windows)
            return false;
        // The prison bed question has no base GMST. Use the phrases in
        // dialogue, the book and the guard's ServeSentence response.
        const Ui::RecordLabels words{ store };
        const auto question = words.reply(0x27981, "Do you");
        const auto choice = words.book(0x2455a, "just want to");
        const auto serve = words.reply(0x281b7, "Serve your time");
        if (!question.empty() && !choice.empty() && !serve.empty()
            && !windows->getGameSettingString("sYes", {}).empty() && !windows->getGameSettingString("sNo", {}).empty())
        {
            const auto prompt = std::format("{} {} {}?", question, Misc::StringUtils::lowerCase(choice),
                Misc::StringUtils::lowerCase(serve));
            windows->interactiveMessageBox(prompt, { "#{sYes}", "#{sNo}" }, true, 0);
            return windows->readPressedButton() == 0;
        }
        // A translated master may only supply the full guard response.
        const auto* info = words.record<ESM4::DialogInfo>(0x281b7);
        std::string prompt;
        if (info && !info->mResponses.empty())
            prompt = info->mResponses.front().mText;
        const Ui::TileMenu menu(*env.getResourceSystem()->getVFS(), "menus/sleep_wait_menu.xml");
        if (prompt.empty())
            prompt = menu.string("_rest");
        prompt += std::format("\n{} {}{}", hours, menu.string("_hour"), hours == 1 ? "" : menu.string("_s"));
        windows->interactiveMessageBox(prompt, { menu.string("_continue"), "#{sCancel}" }, true, 0);
        return windows->readPressedButton() == 0;
    }

    void notifyPrisonPenalties(const MWWorld::ESMStore& store, const std::map<std::uint8_t, int>& losses)
    {
        if (losses.empty())
            return;
        auto* manager = MWBase::Environment::get().getWindowManagerOrNull();
        auto* windows = dynamic_cast<MWGui::WindowManager*>(manager);
        if (!windows)
            return;
        MWGui::GameNotification notice;
        notice.mKind = MWGui::GameNotification::Kind::Message;
        // The stock master supplies the skill and verb in the Alchemy
        // and Alteration hints. Inflect the verb like the skill gain.
        const Ui::RecordLabels words{ store };
        const auto your = words.hint(0xc853f, "Your");
        const auto noun = words.hint(0xc853f, "Skill");
        const auto decrease = words.hint(0xc7595, "Decrease");
        const auto by = words.hint(0x552c8, "By");
        // Release shows one acknowledgement, with the total lost for
        // each affected skill on its own line in actor-value order.
        for (const auto& [skill, amount] : losses)
        {
            if (!amount)
                continue;
            if (!notice.mText.empty())
                notice.mText += '\n';
            const auto name = Ui::skillLabel(store, skill);
            if (!your.empty() && !noun.empty() && !decrease.empty() && !by.empty())
                notice.mText += std::format("{} {} {} {}d {} {}.", your, name, Misc::StringUtils::lowerCase(noun),
                    Misc::StringUtils::lowerCase(decrease), Misc::StringUtils::lowerCase(by), amount);
            else
                notice.mText += std::format("{} -{}", name, amount);
        }
        if (!notice.mText.empty())
            windows->queueGameNotification(std::move(notice));
    }

    SleepingActorChoice chooseSleepingActorAction(const MWWorld::ESMStore& store, bool sneak)
    {
        const auto question = Ui::textSetting(store, "sVampireFeedQuestion");
        // The master only overrides the question. Take the verb from the
        // feeding sound and the alternative from the installed dialogue.
        const auto soundKey = store.findEsm4FormKey("NPCHumanVampireFeed");
        const auto* sound = soundKey ? store.search<ESM4::Sound>(*soundKey) : nullptr;
        constexpr std::string_view prefix = "NPCHumanVampire";
        const auto topicKey = store.findEsm4FormKey(sneak ? "Pickpocket" : "FGD04Choice3");
        const auto* topic = topicKey ? store.search<ESM4::Dialogue>(*topicKey) : nullptr;
        if (question.empty() || !sound || !sound->mEditorId.starts_with(prefix) || !topic || topic->mTopicName.empty())
            return SleepingActorChoice::Activate;
        const auto action = sneak ? topic->mTopicName : topic->mTopicName.substr(0, topic->mTopicName.find(' '));
        auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        if (!windows || action.empty())
            return SleepingActorChoice::Activate;
        windows->interactiveMessageBox(question, { sound->mEditorId.substr(prefix.size()), action }, true, 0);
        switch (windows->readPressedButton())
        {
            case 0: return SleepingActorChoice::Feed;
            case 1: return SleepingActorChoice::Activate;
            default: return SleepingActorChoice::Cancel;
        }
    }

    std::string actionBindingName(int action, bool controller)
    {
        auto& env = MWBase::Environment::get();
        const auto input = env.getInputManager();
        const auto windows = env.getWindowManager();
        auto binding = controller ? input->getActionControllerBindingName(action) : input->getActionKeyBindingName(action);
        constexpr std::string_view mouse = "#{sMouse}";
        if (binding.starts_with(mouse))
            binding.replace(0, mouse.size(), windows->getGameSettingString("sMouse", {}));
        if (binding.empty() || binding == "#{Interface:None}")
            binding = windows->getGameSettingString("Interface:None", {});
        return binding;
    }

    void expandActionNames(std::string& body)
    {
        using namespace MWInput;
        static constexpr std::pair<std::string_view, int> bindings[]{
            { "&sUActnForward;", A_MoveForward }, { "&sUActnBack;", A_MoveBackward },
            { "&sUActnSldleft;", A_MoveLeft }, { "&sUActnSldright;", A_MoveRight },
            { "&sUActnActivate;", A_Activate }, { "&sUActnMenumode;", A_Inventory },
            { "&sUActnRun;", A_Run }, { "&sUActnCrouch;", A_Sneak },
            { "&sUActnCast;", A_ToggleSpell }, { "&sUActnRdyitem;", A_ToggleWeapon },
            { "&sUActnUse;", A_Use }, { "&sUActnBlock;", A_Block },
            { "&sUActnGrab;", A_Grab },
        };
        for (const auto& [token, action] : bindings)
        {
            auto pos = body.find(token);
            if (pos == std::string::npos)
                continue;
            const auto input = MWBase::Environment::get().getInputManager();
            // The shipped PC movement paragraph names the mouse explicitly.
            // Other prompts follow the active device and its current bindings.
            const bool movement = action == A_MoveForward || action == A_MoveBackward || action == A_MoveLeft
                || action == A_MoveRight || action == A_Run;
            auto key = actionBindingName(action, input->joystickLastUsed() && !movement);
            if (movement)
            {
                const auto windows = MWBase::Environment::get().getWindowManager();
                key = Ui::movementInstruction(windows->getGameSettingString("Interface:Push", {}), std::move(key));
            }
            while (pos != std::string::npos)
            {
                body.replace(pos, token.size(), key);
                pos = body.find(token, pos + key.size());
            }
        }
    }

    void showSubtitle(std::string_view text, double duration, bool fromMenu)
    {
        auto* manager = MWBase::Environment::get().getWindowManagerOrNull();
        if (auto* windows = dynamic_cast<MWGui::WindowManager*>(manager))
            windows->showSubtitle(text, static_cast<float>(duration), fromMenu);
    }

    void notifyItemChange(const MWWorld::ConstPtr& item, int delta)
    {
        auto& env = MWBase::Environment::get();
        auto* windows = dynamic_cast<MWGui::WindowManager*>(env.getWindowManagerOrNull());
        if (!windows)
            return;
        // Containers, pockets and shops update their rows in place. A
        // second notice would cover the list and linger after closing it.
        const auto mode = windows->getMode();
        if (mode == MWGui::GM_Barter || mode == MWGui::GM_Container)
            return;
        // Using a filled gem returns to the updated inventory. The
        // recharge menu already showed the soul being consumed.
        if (mode == MWGui::GM_Recharge && delta == -1
            && env.getESMStore()->get<ESM4::SoulGem>().search(item.getCellRef().getRefId()))
            return;
        // The altar owns the success message. A sigil stone instead
        // returns directly to inventory.
        if (mode == MWGui::GM_Enchanting && delta == 1
            && MWWorld::itemEnchantment(*env.getESMStore(), item.getCellRef().getRefId()))
            return;
        // The alchemy menu reports the finished mixture once. The
        // transaction still notifies inventory and script listeners.
        if (mode == MWGui::GM_Alchemy)
        {
            const auto created = windows->getGameSettingString("Interface:PotionCreated", {});
            if (!created.empty())
            {
                if (delta == 1 && item.getType() == ESM::REC_ALCH
                    && (item.get<ESM::Potion>()->mBase->mData.mFlags
                        & (ESM::Potion::OblivionMixture | ESM::Potion::OblivionPoison)))
                {
                    windows->queueHudNotice(std::string(created), {});
                    return;
                }
            }
        }
        const auto& cls = item.getClass();
        // These services show the new spell list, the speaker's response
        // or the skill increase in place of a payment banner.
        const bool service = mode == MWGui::GM_SpellBuying || mode == MWGui::GM_Persuasion || mode == MWGui::GM_Training;
        if (delta < 0 && service && cls.isGold(item))
            return;
        std::string text(cls.getName(item));
        if (text.empty())
            return;
        const auto count = std::abs(static_cast<std::int64_t>(delta));
        if (count > 1)
        {
            const auto suffix = windows->getGameSettingString("Interface:PluralSuffix", {});
            text = std::format("{} {}", count, text);
            if (!suffix.empty())
                text += std::format("({})", suffix);
        }
        text += delta > 0 ? " #{sAddItemtoInventory}" : " #{sAddItemtoInventoryText}";

        windows->queueHudNotice(std::move(text), noticeIcon(cls.getInventoryIcon(item)));
    }

    void notifySpellAdded(const MWWorld::ESMStore& store, const ESM4::Spell& spell)
    {
        auto& env = MWBase::Environment::get();
        auto* windows = dynamic_cast<MWGui::WindowManager*>(env.getWindowManagerOrNull());
        if (!windows || spell.mFullName.empty())
            return;
        const auto added = Ui::textSetting(store, "sAddItemtoSpellList");
        if (added.empty())
            return;
        auto icon = noticeIcon(VFS::Path::Normalized(Ui::spellIcon(store, spell.mEffects)));
        windows->queueHudNotice(std::format("{} {}", spell.mFullName, added), std::move(icon));
    }

    void notifySkillChange(const ESM4::Skill& skill, int before, int after, int nextLevel)
    {
        if (after <= before || !skill.mIndex || !ESM4::AV::isSkill(*skill.mIndex))
            return;
        auto* manager = MWBase::Environment::get().getWindowManagerOrNull();
        auto* windows = dynamic_cast<MWGui::WindowManager*>(manager);
        if (!windows)
            return;
        const auto name = Ui::skillLabel(*MWBase::Environment::get().getESMStore(), skill);
        std::string gain(windows->getGameSettingString("Interface:SkillIncreased", {}));
        if (gain.empty())
            gain = std::format("{} {}", name, after);
        else
            Misc::StringUtils::replaceAll(gain, "%s", name);
        if (nextLevel > 0)
        {
            // The rest reminder is part of the gain that crosses the
            // threshold, even if a mastery message also opens.
            auto prompt = windows->getGameSettingString("sMeditate", {});
            if (prompt.empty())
                prompt = windows->getGameSettingString("Interface:LevelReady", {});
            if (!prompt.empty())
                gain.append(" ").append(prompt);
            else
            {
                const auto& vfs = *MWBase::Environment::get().getResourceSystem()->getVFS();
                const Ui::TileMenu menu(vfs, "menus/sleep_wait_menu.xml");
                gain += std::format(" {} ({} {})", menu.string("_rest"), menu.string("_level"), nextLevel);
            }
        }
        manager->showHudEvent(MWGui::HudEventKind::Gain, std::move(gain));

        // The winning SKIL owns both the illustration and four mastery messages.
        const auto text = [&](std::uint32_t code) {
            for (const auto& sub : skill.mSubRecords)
                if (sub.mType == code)
                    return Ui::recordText(sub);
            return std::string{};
        };
        static constexpr std::pair<int, std::uint32_t> ranks[]{
            { 25, ESM::fourCC("ANAM") }, { 50, ESM::fourCC("JNAM") },
            { 75, ESM::fourCC("ENAM") }, { 100, ESM::fourCC("MNAM") },
        };
        for (const auto& [threshold, code] : ranks)
        {
            if (before >= threshold || after < threshold)
                continue;
            MWGui::GameNotification perk;
            perk.mKind = MWGui::GameNotification::Kind::SkillPerk;
            perk.mText = text(code);
            if (perk.mText.empty())
                continue;
            expandActionNames(perk.mText);
            perk.mIcon = text(ESM::fourCC("ICON"));
            windows->queueGameNotification(std::move(perk));
        }
    }

    void notifyUsedKey(const MWWorld::ESMStore& store, const ESM::RefId& key, bool door)
    {
        const auto* record = store.get<ESM4::Key>().search(key);
        if (!record || record->mFullName.empty())
            return;
        auto prefix = door ? Ui::textSetting(store, "sOpenWithKey") : std::string{};
        if (!prefix.empty() && !prefix.ends_with(' '))
            prefix += ' ';
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->messageBox(prefix + record->mFullName);
    }

    std::string resistedWeaponMessage(const MWWorld::ESMStore& store)
    {
        if (auto text = Ui::textSetting(store, "sNormalWeaponsResisted"); !text.empty())
            return text;
        // The PC master lacks the full setting. Resolve the words from
        // loading tips and dialogue, or use the localized effect name.
        const Ui::RecordLabels words{ store };
        const auto your = words.hint(0xc853f, "Your");
        const auto attack = words.hint(0xc75ab, "attack");
        const auto result = words.reply(0x83f49, "has no effect");
        if (!your.empty() && !attack.empty() && !result.empty())
            return std::format("{} {}.", your, Misc::StringUtils::lowerCase(attack + " " + result));
        if (const auto* resistance = MWWorld::oblivionWeaponEffect(store, ESM::fourCC("RSNW")))
            return resistance->mFullName;
        return {};
    }

    void notifySneakAttack(float multiplier)
    {
        if (!std::isfinite(multiplier) || multiplier <= 1.f)
            return;
        auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        if (!windows)
            return;
        const auto start = windows->getGameSettingString("Interface:SneakAttack", {});
        const auto end = windows->getGameSettingString("Interface:SneakDamage", {});
        if (!start.empty() && !end.empty())
            windows->messageBox(std::format("{}{}{}{}", start, start.ends_with(' ') ? "" : " ", multiplier, end),
                MWGui::ShowInDialogueMode_Never);
    }

    void notifyEmpty(const MWWorld::ESMStore& store, std::string_view name, bool harvest)
    {
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
        {
            auto text = harvest ? Ui::textSetting(store, "sFloraFailureMessage") : std::string{};
            Misc::StringUtils::replaceAll(text, "%s", name);
            if (text.empty())
            {
                const auto none = windows->getGameSettingString("Interface:None", {});
                if (none.empty())
                    return;
                text = name.empty() ? std::string(none) : std::format("{} ({})", name, none);
            }
            windows->messageBox(text);
        }
    }

    std::string unavailableItem(std::string_view name)
    {
        const auto windows = MWBase::Environment::get().getWindowManagerOrNull();
        if (!windows)
            return std::string(name);
        if (name.empty())
            name = windows->getGameSettingString("sMagic", {});
        const auto none = windows->getGameSettingString("Interface:None", {});
        if (name.empty() || none.empty())
            return std::string(name.empty() ? none : name);
        return std::format("{} ({})", name, none);
    }

    namespace
    {
        // Some releases keep the complete sentences in the executable. With
        // no GMST override, show the installed labels and the actual amounts.
        std::string magicCost(const MWWorld::ESMStore& store, float available, float cost)
        {
            const auto windows = MWBase::Environment::get().getWindowManager();
            auto message = Ui::textSetting(store, "sMagicCastInsufficientMagicka");
            if (message.empty())
                message = std::format("{} {:.0f}   {} {:.0f}", windows->getGameSettingString("sDerivedAttributeNameMagicka", {}),
                    available, windows->getGameSettingString("sCastCost", {}), cost);
            return message;
        }

        std::string skillRequired(const MWWorld::ESMStore& store, unsigned skill, int current, unsigned required)
        {
            auto message = Ui::textSetting(store, "sMagicCastInsufficientSkill");
            const auto name = Ui::skillLabel(store, skill);
            if (message.empty())
                message = std::format("{} {} / {}", name, current, required);
            else
                Misc::StringUtils::replaceAll(message, "%s", name);
            return message;
        }

        std::string powerUsed(const MWWorld::ESMStore& store, std::string_view power)
        {
            auto message = Ui::textSetting(store, "sMagicCastPowerUsed");
            if (message.empty())
                message = std::format("{} (0 / 1)", power);
            return message;
        }

        std::string silence(const MWWorld::ESMStore& store)
        {
            auto message = Ui::textSetting(store, "sMagicCastSilenced");
            if (message.empty())
            {
                const auto& effects = store.get<ESM4::EffectSetting>();
                for (const auto& effect : effects)
                    if (effect.mEffectCode == ESM::fourCC("SLNC") && effects.search(effect.mId) == &effect)
                    {
                        message = effect.mFullName;
                        break;
                    }
            }
            return message;
        }
    }

    std::string spellRequirement(MWWorld::World& world, const ESM::FormKey& key, std::string_view name)
    {
        const auto* service = MWMechanics::combatService(world);
        if (!service)
            return {};
        const auto& store = world.getStore();
        try
        {
            const auto cast = MWMechanics::resolvePlayerSpellCast(world, key);
            if (!cast)
                return unavailableItem(name);
            using Result = MWMechanics::PlayerSpellCast::Result;
            switch (cast->check(world, key))
            {
                case Result::Silenced: return silence(store);
                case Result::PowerUsed: return powerUsed(store, name);
                case Result::Skill:
                    return skillRequired(store, cast->mSkill, service->getPlayerIntegerValue(cast->mSkill),
                        cast->requiredSkill());
                case Result::Magicka:
                    return magicCost(store, service->getPlayerValue(ESM4::AV::Magicka), cast->mCost);
                case Result::Ready: return {};
            }
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "Cannot display spell requirements for " << key.serialize() << ": " << error.what();
        }
        return unavailableItem(name);
    }

    void notifyMagicCost(const MWWorld::ESMStore& store, float available, float cost)
    {
        MWBase::Environment::get().getWindowManager()->messageBox(magicCost(store, available, cost));
    }

    void notifySkillRequired(const MWWorld::ESMStore& store, unsigned skill, int current, unsigned required)
    {
        MWBase::Environment::get().getWindowManager()->messageBox(skillRequired(store, skill, current, required));
    }

    void notifyPowerUsed(const MWWorld::ESMStore& store, std::string_view power)
    {
        MWBase::Environment::get().getWindowManager()->messageBox(powerUsed(store, power));
    }

    void notifySilenced(const MWWorld::ESMStore& store)
    {
        if (const auto message = silence(store); !message.empty())
            MWBase::Environment::get().getWindowManager()->messageBox(message);
    }

    void notifyMagicka(const MWWorld::ESMStore& store, float current, float maximum, bool restored)
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        auto message = Ui::textSetting(store, restored ? "sWelkyndStoneMessage" : "sMagicAlreadyFull");
        if (message.empty())
            message = windows->getGameSettingString(restored ? "Interface:WelkyndUsed" : "Interface:WelkyndFull", {});
        if (message.empty())
            message = std::format("{} {:.0f} / {:.0f}", windows->getGameSettingString("sDerivedAttributeNameMagicka", {}),
                current, maximum);
        windows->messageBox(message);
    }

    void notifyQuest(MWWorld::World& world, const ESM4::Quest& quest,
        const ESM4::RuntimeQuestJournalStage& update, bool first, bool finished)
    {
        auto* windows = dynamic_cast<MWGui::WindowManager*>(MWBase::Environment::get().getWindowManagerOrNull());
        if (!windows)
            return;

        // Completion without a note still belongs to the saved journal.
        // For example, MQ01:100 follows the actual instructions at 90.
        auto notes = Ui::questNotifications(quest.mJournalEntries, update.mStage, update.mEntries);
        if (notes.empty())
            return;

        const auto date = world.getTimeManager()->getEpochTimeStamp();
        const auto icon = quest.mFileName.empty() ? "quest/icon_miscellaneous.dds" : quest.mFileName;
        MWGui::GameNotification notice;
        notice.mTitle = quest.mQuestName;
        notice.mIcon = "menus/icons/" + icon;
        notice.mDate = Ui::journalDate(world.getStore(), date);
        notice.mFirst = first;
        notice.mFinished = finished;
        // The journal and notification queue belong to the same retained GUI
        // runtime. The selected form key survives reordering and save/load.
        auto* journal = dynamic_cast<Ui::QuestJournal*>(windows->getGameJournal());
        if (journal && quest.mFormKey.isContent())
            for (const auto ordinal : update.mEntries)
                journal->recordDate({ quest.mFormKey, update.mStage, ordinal }, { date.mDay, date.mMonth, date.mYear });
        if (!finished && journal && !quest.mFormKey.isNull())
        {
            if (MWWorld::shouldTrackOblivionQuestUpdate(world, journal->tracked(), quest.mFormKey))
                journal->trackQuest(quest.mFormKey);
            else
            {
                notice.mCanTrackQuest = [journal, key = quest.mFormKey] { return journal->tracked() != key; };
                notice.mTrackQuest = [journal, key = quest.mFormKey] { journal->trackQuest(key); };
            }
        }
        // A single stage may have several separate notes, e.g. MQ02:20.
        // Preserve the saved stage and date while acknowledging each in order.
        for (auto& body : notes)
        {
            expandActionNames(body);
            notice.mText = std::move(body);
            windows->queueGameNotification(notice);
            notice.mFirst = false;
        }
    }

    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows)
    {
        MWWorld::Game::setLockpickPrompt(world, [&world, &windows](const MWWorld::LockpickRequest& request) {
            MWGui::OblivionLockpickDialog dialog(world, request);
            windows.showBlockingModal(dialog, [&] { return !dialog.result(); });
            return dialog.result().value_or(MWWorld::LockpickResult{});
        });
        MWGui::WindowManager::GameWindows ui;
        // Prefer the supplied menu strings over the compatibility settings
        // generated for shared code. Explicit plugin settings still win.
        ui.mLoadMenuLabels = [](const MWWorld::ESMStore& store) {
            MWGui::WindowManager::MenuLabels result;
            const auto& vfs = *MWBase::Environment::get().getResourceSystem()->getVFS();
            const Ui::TileMenu menu(vfs, "menus/message_menu.xml");
            for (const auto& [id, tag] : { std::pair{ "sBack", "_back" }, { "sNext", "_next" },
                     { "sOK", "_ok" }, { "sCancel", "_cancel" }, { "sDone", "_done" },
                     { "sMagic", "_magic" }, { "sCastCost", "_cost" },
                     { "sDerivedAttributeNameMagicka", "_magicka" } })
            {
                if (Ui::textSetting(store, id).empty())
                    result.emplace(id, menu.string(tag));
            }
            result.emplace("Interface:OK", menu.string("_ok"));
            result.emplace("Interface:Cancel", menu.string("_cancel"));
            result.emplace("Interface:None", menu.string("_none"));
            result.emplace("Interface:Rest", menu.string("_rest"));
            result.emplace("Interface:Wait",
                Ui::waitLabel(menu.string("_rest"), menu.string("_saveonrest"), menu.string("_saveonwait")));
            result.emplace("Interface:RestPrompt", menu.string("_restquestion"));
            result.emplace("Interface:WaitPrompt", menu.string("_waitquestion"));
            result.emplace("Interface:Hour", menu.string("_hour"));
            result.emplace("Interface:PluralSuffix", menu.string("_s"));
            const auto missing = Ui::recordWord(menu.string("_missing"), "Missing");
            const auto content = Ui::recordWord(menu.string("_downloaded_content"), "Content");
            result.emplace("Interface:MissingContent",
                missing.empty() || content.empty() ? menu.string("_warning") : missing + " " + content);
            const Ui::RecordLabels words{ store };
            itemLabels(result, words);
            promptLabels(result, words, menu);
            // The master has the Autosave command and the participle
            // in separate records. An explicit GMST takes precedence.
            const auto saving = words.book(0x1fb53, "saving");
            auto autosave = Ui::textSetting(store, "sAutoSaving");
            if (autosave.empty() && !saving.empty())
            {
                if (const auto* script = words.record<ESM4::Script>(0x1922d))
                {
                    const auto verb = Ui::recordWord(script->mScript.scriptSource, "Autosave");
                    if (!verb.empty())
                        autosave = verb.substr(0, 4) + Misc::StringUtils::lowerCase(saving) + "...";
                }
            }
            result.emplace("Interface:Autosaving", autosave.empty() ? menu.string("_save") : autosave);
            const auto quick = words.book(0x6a835, "quick");
            auto quicksave = Ui::textSetting(store, "sQuickSaving");
            if (quicksave.empty() && !quick.empty() && !saving.empty())
                quicksave = quick + Misc::StringUtils::lowerCase(saving) + "...";
            result.emplace("Interface:Quicksaving", quicksave.empty() ? menu.string("_save") : quicksave);
            const auto denial = words.book(0xc56d9, "You can't");
            const auto condition = words.book(0x8dcca, "while the");
            const auto subject = words.book(0x552c9, "game is");
            const auto paused = menu.string("_paused");
            for (const auto& [id, action] : { std::pair{ "Interface:QuicksavePaused", "_save" },
                     { "Interface:QuickloadPaused", "_load" } })
            {
                auto warning = paused;
                const auto verb = menu.string(action);
                if (!quick.empty() && !verb.empty() && !denial.empty() && !condition.empty()
                    && !subject.empty() && !paused.empty())
                    warning = denial + " " + quick + Misc::StringUtils::lowerCase(verb + " " + condition
                        + " " + subject + " " + paused) + ".";
                result.emplace(id, std::move(warning));
            }
            if (const auto used = Ui::recordWord(Ui::textSetting(store, "sVarlaStoneMessage"), "used"); !used.empty())
                result.emplace("Interface:ItemUsed", Misc::StringUtils::lowerCase(used));
            auto increased = Ui::textSetting(store, "sSkillIncreased");
            if (increased.empty())
            {
                // The stock master leaves this GMST out. Both phrases
                // occur in the Alchemy and Thief loading hints.
                const auto your = words.hint(0xc853f, "Your");
                const auto skill = words.hint(0xc853f, "Skill");
                const auto verb = words.hint(0x6ab28, "Increased");
                if (!your.empty() && !skill.empty() && !verb.empty())
                    increased = std::format("{} %s {} {}.", your, Misc::StringUtils::lowerCase(skill),
                        Misc::StringUtils::lowerCase(verb));
            }
            result.emplace("Interface:SkillIncreased", std::move(increased));
            const auto you = words.hint(0x6aae8, "You");
            const auto created = words.book(0x24590, "have created a");
            const auto potion = words.book(0x6a801, "Potion");
            const auto namePrompt = menu.string("_name");
            const auto nameWord = Ui::recordWord(namePrompt, "Name");
            result.emplace("Interface:NamePotion",
                nameWord.empty() || potion.empty() ? namePrompt : nameWord + " " + potion);
            result.emplace("Interface:AddIngredient", menu.string("_addingredient"));
            result.emplace("Interface:AlchemyEffects", menu.string("_effects"));
            const auto fresh = menu.string("_new");
            if (!you.empty() && !created.empty() && !fresh.empty())
            {
                const auto prefix = you + " " + Misc::StringUtils::lowerCase(created + " " + fresh) + " ";
                if (!potion.empty())
                    result.emplace("Interface:PotionCreated", prefix + Misc::StringUtils::lowerCase(potion));
                const auto congratulations = words.book(0x243ec, "Congratulations");
                const auto success = [&](const char* key, const std::string& noun) {
                    if (!congratulations.empty() && !noun.empty())
                        result.emplace(key, congratulations + "! " + prefix + Misc::StringUtils::lowerCase(noun) + ".");
                };
                success("Interface:SpellCreated", words.hint(0xc75b4, "spell"));
                success("Interface:ItemEnchanted", words.book(0x78563, "enchanted item"));
            }
            if (const auto success = words.book(0x73a69, "Successful"); !success.empty())
                result.emplace("Interface:SaveSuccessful",
                    menu.string("_save") + " " + Misc::StringUtils::lowerCase(success) + ".");
            // The load instructions name the object, and the script
            // source supplies the past tense absent from the menus.
            if (const auto* script = words.record<ESM4::Script>(0x3da56))
            {
                const auto object = Ui::recordWord(menu.string("_loadmenuinstructions"), "Save game");
                const auto deleted = Ui::recordWord(script->mScript.scriptSource, "deleted");
                if (!object.empty() && !deleted.empty())
                    result.emplace("Interface:SaveDeleted", object + " " + Misc::StringUtils::lowerCase(deleted) + ".");
            }
            result.emplace("Interface:Push", Misc::StringUtils::lowerCase(words.reply(0x2508c, "push")));
            // The title XML supplies individual commands. sContinueText is
            // the separate post-defeat prompt, not the title question.
            if (Ui::textSetting(store, "sYes").empty())
                result.emplace("sYes", words.reply(0x104dd, "Yes"));
            auto no = Ui::textSetting(store, "sNo");
            if (no.empty())
            {
                no = words.reply(0x1e8e0, "No");
                result.emplace("sNo", no);
            }
            const auto leave = Ui::textSetting(store, "sReturnToMainMenu");
            const auto mainMenu = Ui::recordWord(leave, "Main Menu");
            if (!mainMenu.empty())
                result.emplace("Interface:MainMenu", Ui::recordWord(mainMenu, "Main") + " "
                    + Ui::recordWord(mainMenu, "Menu"));
            if (const auto game = Ui::recordWord(menu.string("_loadmenuinstructions"), "Game"); !game.empty())
            {
                using Misc::StringUtils::lowerCase;
                result.emplace("Interface:ExitGame", menu.string("_exit") + " " + game);
                result.emplace("Interface:StartQuestion", menu.string("_start") + " "
                    + lowerCase(menu.string("_new")) + " " + lowerCase(game) + "?");
                if (const auto article = Ui::recordWord(leave, "the"); !article.empty())
                    result.emplace("Interface:ExitQuestion", menu.string("_exit") + " "
                        + lowerCase(article) + " " + lowerCase(game) + "?");
                const auto from = words.hint(0xcad04, "from your");
                const auto last = words.reply(0x3378d, "last");
                const auto saved = words.reply(0x8dd5d, "saved");
                const auto games = words.book(0x243fd, "games");
                if (!no.empty() && !saved.empty() && !games.empty())
                    result.emplace("Interface:NoSavedGames", no + " " + lowerCase(saved + " " + games) + ".");
                if (!from.empty() && !last.empty() && !saved.empty())
                    result.emplace("Interface:ContinueQuestion", menu.string("_continue") + " "
                        + lowerCase(from + " " + last + " " + saved + " " + game) + "?");
            }
            if (const auto copy = words.reply(0x22b50, "Copy"); !copy.empty())
                result.emplace("Interface:Copy", copy);
            // The installed XML only supplies a heading for new quests. Keep
            // the quest name as the fallback when the other words are absent.
            if (const auto quest = Ui::recordWord(menu.string("_questadded"), "Quest"); !quest.empty())
            {
                using Misc::StringUtils::lowerCase;
                if (const auto added = Ui::recordWord(menu.string("_questadded"), "Added"); !added.empty())
                    result.emplace("Interface:QuestAdded", quest + " " + lowerCase(added));
                // The past tense occurs in MG07's quest stage notes (SCTX).
                // Masters stripped of script source can still use the dialogue.
                std::string update;
                if (const auto* script = words.record<ESM4::Script>(0x2db96))
                    update = Ui::recordWord(script->mScript.scriptSource, "updated");
                if (update.empty())
                    update = words.reply(0x35672, "Update");
                if (!update.empty())
                    result.emplace("Interface:QuestUpdate", quest + " " + lowerCase(update));
                if (const auto completed = words.reply(0x2acbf, "Completed"); !completed.empty())
                    result.emplace("Interface:QuestCompleted", quest + " " + lowerCase(completed));
            }
            if (const auto key = store.findEsm4FormKey("MQ01"))
                if (const auto* tutorial = store.search<ESM4::Quest>(*key))
                {
                    const auto make = words.book(0x82597, "Make this");
                    const auto my = words.book(0x8f7bb, "my");
                    std::string action;
                    if (!make.empty() && !my.empty())
                        action = make + " " + Misc::StringUtils::lowerCase(my);
                    if (auto label = Ui::questTrackingLabel(tutorial->mJournalEntries, action); !label.empty())
                        result.emplace("Interface:TrackQuest", std::move(label));
                }
            if (Ui::textSetting(store, "sMouse").empty())
            {
                const auto sensitivity = menu.string("_mousesensitivity");
                result.emplace("sMouse", sensitivity.substr(0, sensitivity.find(' ')));
            }
            return result;
        };
        ui.mContainers = &containerRules();
        ui.mConsole = &consoleRules();
        ui.mDialogue = &dialogueRules();
        ui.mBreath = [&world](const MWWorld::Ptr& ptr) { return MWWorld::Game::getBreath(world, ptr); };
        ui.mIndependentCharacterDialogs = true;
        ui.mRest.mRequireBed = true;
        ui.mRest.mAllowInterruption = false;
        ui.mRest.mUntilHealed = false;
        ui.mRest.mRejectLocation = [](bool inWater, bool inAir) {
            const auto& env = MWBase::Environment::get();
            const auto game = env.getWorld();
            const auto player = game->getPlayerPtr();
            const auto setting = waitLocationError(inAir, inWater && game->isSwimming(player),
                inWater && game->isUnderwater(player, BreathHeightRatio));
            if (setting.empty())
                return false;
            const auto manager = env.getWindowManager();
            const auto text = manager->getGameSettingString(setting, {});
            if (text.empty())
                playMenuSound(*env.getESMStore(), "UIMenuCancel");
            else
                manager->interactiveMessageBox(text, { "#{sOK}" });
            return true;
        };
        ui.mRest.mCombatError = [](bool bed) -> std::string_view {
            return bed ? "#{sNoSleepCombat}" : "#{sNoWaitInCombat}";
        };
        ui.mRest.mHours = [](int hours) -> std::string {
            const auto manager = MWBase::Environment::get().getWindowManager();
            return std::format("{} {}{}", hours, manager->getGameSettingString("Interface:Hour", {}),
                hours == 1 ? "" : manager->getGameSettingString("Interface:PluralSuffix", {}));
        };
        ui.mRest.mSleepButton = "#{Interface:Rest}";
        ui.mRest.mWaitButton = "#{Interface:Wait}";
        ui.mRest.mSleepPrompt = "#{Interface:RestPrompt}";
        ui.mRest.mWaitPrompt = "#{Interface:WaitPrompt}";
        ui.mRest.mAdvanceHour = [&world](bool sleeping, int cur, int total) {
            MWWorld::Game::restHour(world, sleeping);
            Log(Debug::Info) << "M13 native rest hour: sleeping=" << (sleeping ? "true" : "false")
                             << " completed=" << cur << " total=" << total;
        };
        ui.mLevelup.mMusic = triumphMusic;
        ui.mLevelup.mCoin = "textures/menus/icons/clutter/icongold.dds";
        ui.mLevelup.mMultiplier = "+";
        ui.mLevelup.mRequireAllChoices = true;
        ui.mLevelup.mTooltip = [](const ESM::Attribute& attribute) {
            const auto& id = attribute.mId.getValue();
            const auto manager = MWBase::Environment::get().getWindowManager();
            return std::pair{ std::string(manager->getGameSettingString("sAttributeDesc" + id, {})),
                "textures/menus/level_up/attributes_icons/attributes_icon_large_" + id + ".dds" };
        };
        ui.mLevelup.mHeading = [&world](int level) {
            const auto icon = Ui::characterIdentity(world)[2].mIcon;
            return MWGui::LevelupRules::Heading{ icon.empty() ? "" : "textures/" + icon,
                "#{sLevel} " + std::to_string(level), "#{Interface:LevelUpAttributes}" };
        };
        ui.mLevelup.mAdvance = [&world](std::span<const ESM::Attribute::AttributeID> choices) {
            return MWWorld::advanceOblivionPlayerLevel(world, choices);
        };
        ui.mScriptedMenuUnlock = false;
        ui.mRestRequiresChargen = false;
        ui.mEncumbranceMessage = "#{sOverEncumbered}";
        ui.mSpellName = [](const MWWorld::ESMStore& store, const ESM::RefId& id) -> const std::string& {
            if (id.is<ESM::GeneratedRefId>())
                return store.get<ESM::Spell>().find(id)->mName;
            return store.get<ESM4::Spell>().find(id)->mFullName;
        };
        ui.mHasSpell = [](const MWWorld::ESMStore& store, const ESM::RefId& id) {
            return id.is<ESM::GeneratedRefId>() ? store.get<ESM::Spell>().search(id) != nullptr
                                                : store.get<ESM4::Spell>().search(id) != nullptr;
        };
        ui.mItemCharge = [](const MWWorld::ESMStore& store, const MWWorld::Ptr& item) {
            const auto* book = item.isEmpty() ? nullptr : store.get<ESM4::Book>().search(item.getCellRef().getRefId());
            if (!book || !MWWorld::resolveOblivionScrollEnchantment(store, *book))
                throw std::invalid_argument("unsupported native selected magic item");
            return 100;
        };
        auto& keys = ui.mQuickKeys;
        keys.mKeyCount = 8;
        keys.mTitle = "#{Interface:Hotkeys}";
        keys.mInstructions = "#{Interface:HotkeyInstructions}";
        keys.mAssign = "#{Interface:AssignHotkey}";
        keys.mItem = "#{Interface:Item}";
        keys.mMagic = "#{Interface:Magic}";
        keys.mUnassign = "#{Interface:Unassign}";
        keys.mChooseItem = "#{Interface:ChooseItem}";
        keys.mAssignItem = [&world](const ESM::RefId& id, int slot) { return MWWorld::Game::setPlayerHotkey(world, id, slot); };
        keys.mReconcile = [&world](ESM::QuickKeys& saved) { return reconcileHotkeys(MWWorld::Game::playerItemHotkeys(world), saved); };
        windows.setItemFrameFallback(sItemFrameFallback);
        windows.configure(std::move(ui));
    }
}
