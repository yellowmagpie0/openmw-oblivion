#include "characterdata.hpp"
#include "locktext.hpp"
#include "recordlabels.hpp"

#include <games/oblivion/rules/locklevels.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/classprojection.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>
#include <games/oblivion/rules/characterdefaults.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/toutf8/toutf8.hpp>

#include <algorithm>
#include <bit>
#include <set>

namespace Oblivion::Ui
{
    namespace
    {
        bool hasTemporaryClass(const MWWorld::ESMStore& store, ESM::RefId classId)
        {
            std::uint32_t temporary = ESM4::DefaultTemporaryClass;
            for (const auto& setting : store.get<ESM4::GameSetting>())
                if (Misc::StringUtils::ciEqual(setting.mEditorId, ESM4::TemporaryClassSetting))
                    if (auto* value = std::get_if<std::int32_t>(&setting.mData))
                        temporary = std::bit_cast<std::uint32_t>(*value);
            const auto id = store.resolveEsm4RuntimeFormId(temporary);
            return id && classId == ESM::RefId(*id);
        }
    }

    bool confirmCharacter(const std::string& question, bool yesFirst)
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        const bool named = !windows->getGameSettingString("sNo", {}).empty()
            && !windows->getGameSettingString("sYes", {}).empty();
        const auto no = named ? "#{sNo}" : "#{sCancel}";
        const auto yes = named ? "#{sYes}" : "#{sOK}";
        windows->interactiveMessageBox(question, { yesFirst ? yes : no, yesFirst ? no : yes }, true, 0);
        // Loading or leaving the game can interrupt the choice. The state
        // manager owns the answer to the separate Leave Game prompt.
        if (windows->containsMode(MWGui::GM_MainMenu))
            return false;
        return windows->readPressedButton() == (yesFirst ? 0 : 1);
    }

    bool confirmChoice(const MWWorld::ESMStore& store, const MWGui::MenuView& view, CharacterChoice choice,
        const std::string& name)
    {
        const auto prefix = recordWord(textSetting(store, "sLoadWhilePlaying"), "Are you sure you want to");
        const RecordLabels words{ store };
        const auto be = words.reply(0x1fb31, "be");
        std::string phrase;
        if (choice == CharacterChoice::BirthSign)
            phrase = words.hint(0x6ab2d, "born under the sign of");
        else
        {
            const bool vowel = !name.empty() && std::string_view("AEIOUaeiou").find(name.front()) != std::string_view::npos;
            phrase = vowel ? words.reply(0x81dce, "an") : recordWord(view.string("_selectclass"), "a");
        }
        if (prefix.empty() || be.empty() || phrase.empty())
        {
            const auto label = choice == CharacterChoice::BirthSign ? "_birthsign"
                : choice == CharacterChoice::Race ? "_race" : "_class";
            return confirmCharacter(view.string(label) + " " + name + "?");
        }
        return confirmCharacter(prefix + " " + Misc::StringUtils::lowerCase(be + " " + phrase) + " " + name + "?");
    }

    std::string textSetting(const MWWorld::ESMStore& store, std::string_view key)
    {
        const auto& settings = store.get<ESM4::GameSetting>();
        for (const auto& setting : settings)
            if (Misc::StringUtils::ciEqual(setting.mEditorId, key) && settings.search(setting.mId) == &setting)
                if (const auto* text = std::get_if<std::string>(&setting.mData))
                    return *text;
        return {};
    }

    std::string lockLabel(const MWWorld::ESMStore& store, int level, bool effect)
    {
        const auto category = Lockpick::difficulty(level, [&](std::string_view id, std::int32_t fallback) {
            const auto key = store.findEsm4FormKey(id);
            const auto* gmst = key ? store.search<ESM4::GameSetting>(*key) : nullptr;
            const auto* value = gmst ? std::get_if<std::int32_t>(&gmst->mData) : nullptr;
            return value ? *value : fallback;
        });
        constexpr std::array labels{ "sLockLevelNameVeryEasy", "sLockLevelNameEasy", "sLockLevelNameAverage",
            "sLockLevelNameHard", "sLockLevelNameVeryHard", "sLockLevelNameImpossible" };
        auto label = textSetting(store, labels[category]);
        const auto noun = effect ? textSetting(store, "sMagicEffectItemLock") : std::string();
        if (label.empty())
        {
            constexpr std::array ids{ "ScrollStandardOpen1Novice", "ScrollStandardOpen2Apprentice",
                "ScrollStandardOpen3Journeyman", "ScrollStandardOpen4Expert", "ScrollStandardOpen5Master" };
            OpenScrollNames names;
            for (std::size_t i = 0; i < names.size(); ++i)
            {
                const auto key = store.findEsm4FormKey(ids[i]);
                const auto* book = key ? store.search<ESM4::Book>(*key) : nullptr;
                if (book && !(book->mFlags & ESM4::Rec_Deleted))
                    names[i] = book->mFullName;
            }
            label = scrollDifficulty(names, category, effect && noun.empty());
        }
        if (label.empty())
            label = std::to_string(std::max(0, level));
        if (!noun.empty())
            label += " " + noun;
        return label;
    }

    std::string skillLabel(const MWWorld::ESMStore& store, const ESM4::Skill& definition)
    {
        if (!definition.mFullName.empty())
            return definition.mFullName;
        // The stock SKIL records have EDID and no FULL. Prefer a localized
        // setting, then split the words in the record's own identifier.
        std::string_view id = definition.mEditorId;
        if (id.starts_with("Skill"))
            id.remove_prefix(5);
        if (auto name = textSetting(store, "sSkillName" + std::string(id)); !name.empty())
            return name;
        std::string name;
        for (std::size_t i = 0; i < id.size(); ++i)
        {
            const char c = id[i];
            if (i && c >= 'A' && c <= 'Z' && id[i - 1] >= 'a' && id[i - 1] <= 'z')
                name += ' ';
            const bool preposition = i && i + 2 < id.size() && id.substr(i, 2) == "To"
                && id[i + 2] >= 'A' && id[i + 2] <= 'Z';
            name += preposition ? 't' : c;
        }
        return name;
    }

    std::string skillLabel(const MWWorld::ESMStore& store, unsigned actorValue)
    {
        const auto& definitions = store.get<ESM4::Skill>();
        for (const auto& definition : definitions)
            if (definition.mIndex == actorValue && definitions.search(definition.mId) == &definition)
                return skillLabel(store, definition);
        return {};
    }

    std::string recordText(const ESM4::RawSubRecord& sub)
    {
        if (sub.mData.empty())
            return {};
        const std::string_view bytes(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size());
        ToUTF8::Utf8Encoder encoder(ToUTF8::WINDOWS_1252);
        return std::string(encoder.getUtf8(bytes.substr(0, bytes.find('\0'))));
    }

    std::string specializationIcon(unsigned specialization)
    {
        constexpr std::array artwork{ "warrior", "mage", "thief" };
        if (specialization >= artwork.size())
            return {};
        return "menus/level_up/class_creation/class_creation_" + std::string(artwork[specialization]) + ".dds";
    }

    std::array<CharacterField, 3> characterIdentity(MWWorld::World& world)
    {
        const auto& store = world.getStore();
        const auto& npc = *world.getPlayerPtr().get<ESM::NPC>()->mBase;
        std::array<CharacterField, 3> result;
        if (const auto* race = store.get<ESM4::Race>().search(npc.mRace))
            result[0] = { race->mFullName, race->mDesc, {} };
        if (const auto* sign = store.get<ESM4::BirthSign>().search(world.getPlayer().getBirthSign()))
            result[1] = { sign->mFullName, sign->mDescription, sign->mIcon };
        if (const auto* cls = store.get<ESM4::Class>().search(npc.mClass))
            result[2] = { cls->mFullName, cls->mDesc, cls->mIcon };
        else if (const auto* custom = store.get<ESM::Class>().search(npc.mClass))
            result[2] = { custom->mName, custom->mDescription, specializationIcon(custom->mData.mSpecialization) };
        // During the tutorial both unchosen fields use the placeholder
        // supplied by the character generation class in the master.
        if (world.getPlayer().getBirthSign().empty() && hasTemporaryClass(store, npc.mClass))
            result[1].mName = result[2].mName;
        return result;
    }

    std::vector<CharacterSkill> characterSkills(MWWorld::World& world)
    {
        const auto& store = world.getStore();
        const auto player = world.getPlayerPtr();
        const auto& stats = player.getClass().getNpcStats(player);
        const auto classId = player.get<ESM::NPC>()->mBase->mClass;
        const auto& ids = MWWorld::oblivionSkillIds();
        std::set<unsigned> majors;
        if (!hasTemporaryClass(store, classId))
        {
            if (const auto* cls = store.get<ESM4::Class>().search(classId))
                majors.insert(cls->mData.mMajorSkills.begin(), cls->mData.mMajorSkills.end());
            else if (const auto* custom = store.get<ESM::Class>().search(classId))
                MWWorld::visitOblivionMajors(custom->mData.mSkills, [&](std::size_t, const ESM::RefId& skill) {
                    if (const auto it = std::ranges::find(ids, skill); it != ids.end())
                        majors.insert(ESM4::AV::skillId(it - ids.begin()));
                });
        }

        std::vector<CharacterSkill> result;
        const auto& definitions = store.get<ESM4::Skill>();
        for (const auto& definition : definitions)
        {
            if (!definition.mIndex || !ESM4::AV::isSkill(*definition.mIndex) || !definition.mData
                || definitions.search(definition.mId) != &definition)
                continue;
            auto& row = result.emplace_back();
            row.mId = *definition.mIndex;
            row.mSpecialization = definition.mData->mSpecialization;
            row.mGoverningAttribute = definition.mData->mGoverningAttribute;
            const auto index = ESM4::AV::skillIndex(row.mId);
            row.mName = skillLabel(store, definition);
            for (const auto& sub : definition.mSubRecords)
            {
                if (sub.mType == ESM::fourCC("DESC"))
                    row.mDescription = recordText(sub);
                else if (sub.mType == ESM::fourCC("ICON"))
                    row.mIcon = recordText(sub);
            }
            const auto& skill = stats.getSkill(ids[index]);
            row.mValue = static_cast<int>(skill.getModified());
            row.mBase = static_cast<int>(skill.getBase());
            row.mMajor = majors.contains(row.mId);
            row.mExperience = skill.getProgress();
            row.mRequirement = MWWorld::oblivionPlayerSkillProgressRequirement(store, player, row.mId);
        }
        std::sort(result.begin(), result.end(), [](const CharacterSkill& a, const CharacterSkill& b) {
            return a.mMajor != b.mMajor ? a.mMajor : a.mId < b.mId;
        });
        return result;
    }

    std::vector<FactionRank> characterFactions(const MWWorld::World& world)
    {
        std::vector<FactionRank> result;
        const auto player = ESM::FormKey::dynamic("player", 1);
        const bool female = !world.getPlayerConstPtr().get<ESM::NPC>()->mBase->isMale();
        for (const auto& entry : MWWorld::Game::getReferenceFactions(world, player))
        {
            const auto* record = world.getStore().get<ESM4::Faction>().search(ESM::FormId::fromUint32(entry.faction));
            if (!record || entry.rank < 0 || record->mFullName.empty() || record->has(ESM4::FactionFlag::Hidden))
                continue;
            auto& row = result.emplace_back();
            row.mName = record->mFullName;
            int rank = -1;
            for (const auto& sub : record->mSubRecords)
            {
                if (sub.mType == ESM::fourCC("RNAM") && sub.mData.size() == 4)
                {
                    rank = sub.mData[0] | sub.mData[1] << 8 | sub.mData[2] << 16 | sub.mData[3] << 24;
                    continue;
                }
                if (rank != entry.rank && rank != entry.rank + 1)
                    continue;
                if (rank == entry.rank && sub.mType == ESM::fourCC("INAM"))
                    row.mIcon = recordText(sub);
                auto& name = rank == entry.rank ? row.mRank : row.mNext;
                if ((sub.mType == ESM::fourCC("MNAM") && name.empty())
                    || (sub.mType == ESM::fourCC("FNAM") && female))
                    if (auto title = recordText(sub); !title.empty())
                        name = std::move(title);
            }
        }
        return result;
    }
}
