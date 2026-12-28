#include "playerstatistics.hpp"

#include "characterdata.hpp"
#include "questguidance.hpp"
#include "recordlabels.hpp"

#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <components/esm4/loadingr.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>

#include <algorithm>
#include <array>

namespace Oblivion::Ui
{
    namespace
    {
        std::string together(std::string first, const std::string& second)
        {
            if (first.empty() || second.empty())
                return {};
            return first + ' ' + second;
        }

        auto skillRanks(const RecordLabels& text)
        {
            return std::array{ text.hint(0x6ab1c, "Novice"), text.reply(0x1badc, "Apprentice"),
                text.reply(0x1bada, "Journeyman"), text.hint(0x6ab1a, "Expert"), text.hint(0x6ab1b, "Master") };
        }

        int skillRank(const CharacterSkill& skill)
        {
            return std::clamp(skill.mBase, 0, 100) / 25;
        }
    }

    std::vector<CharacterSkill> statsSkills(MWWorld::World& world, const MWGui::MenuView& menu)
    {
        const auto& store = world.getStore();
        const RecordLabels text{ store };
        const auto ranks = skillRanks(text);
        auto attribute = textSetting(store, "sGoverningAttribute");
        if (attribute.empty())
        {
            attribute = menu.string("_attribute");
            if (const auto word = text.reply(0x37833, "Governing"); !word.empty())
                attribute = together(word, attribute);
        }
        const auto level = menu.string("_level");
        auto skills = characterSkills(world);
        for (auto& skill : skills)
        {
            const auto name = menu.string("_" + std::string(sAttributeNames.at(skill.mGoverningAttribute)));
            if (!attribute.empty() && !name.empty())
                skill.mDescription += "\n\n" + together(attribute, name);
            const auto& rank = ranks[skillRank(skill)];
            if (!level.empty() && !rank.empty())
                skill.mDescription += "\n\n" + level + ": " + rank;
        }
        return skills;
    }

    std::string crimeMessage(const MWWorld::ESMStore& store, int bounty)
    {
        if (auto message = textSetting(store, "sCrimeMessage"); !message.empty())
            return message;
        auto label = textSetting(store, "sMiscBounty");
        if (label.empty())
        {
            label = RecordLabels{ store }.bounty();
            if (label.empty())
                return {};
            label += ':';
        }
        return label + ' ' + std::to_string(bounty);
    }

    PlayerStatistics playerStatistics(MWWorld::World& world, const MWGui::MenuView& menu)
    {
        using namespace ESM4::MiscStat;
        PlayerStatistics rows;
        const auto* scripts = MWWorld::scriptHost(world);
        if (!scripts)
            return rows;
        const auto& store = world.getStore();
        const RecordLabels text{ store };
        const auto add = [&](std::string_view key, std::int64_t value, std::string fallback) {
            auto label = textSetting(store, key);
            if (label.empty() && !fallback.empty())
                label = std::move(fallback) + ':';
            if (!label.empty())
                rows.emplace_back(std::move(label), std::to_string(value));
        };
        const auto count = [&](std::string_view key, Index index, std::string fallback) {
            add(key, scripts->playerMiscStat(index), std::move(fallback));
        };
        const auto separate = [&] {
            if (!rows.empty() && !rows.back().first.empty())
                rows.emplace_back();
        };
        // The base master omits most of these GMSTs. For inflected
        // English labels, take the endings from the same installed text.
        const auto horses = text.reply(0x29fc5, "Horses");
        const auto plural = [&](std::string word, std::size_t length = 1) {
            if (!word.empty() && horses.size() > length)
                word += horses.substr(horses.size() - length);
            return word;
        };

        const auto days = text.topic(0x1524e, "Days");
        const auto quests = text.reply(0x2b6f4, "Quests");
        const auto journal = MWWorld::getOblivionJournal(world);
        const auto finished = std::ranges::count(journal, true, &MWWorld::OblivionJournalQuest::mFinished);
        add("sMiscGameDaysPlayed", world.getTimeStamp().getDay(), together(days, text.reply(0x35673, "Passed")));
        add("sMiscActiveQuests", journal.size() - finished, together(text.reply(0x910fa, "Active"), quests));
        add("sMiscQuestsCompleted", finished, together(quests, text.reply(0x2acbf, "Completed")));

        separate();
        auto skill = menu.string("_skill");
        if (skill.ends_with(':'))
            skill.pop_back();
        count("sMiscSkillAdvances", SkillIncreases, together(skill, text.hint(0x6aae0, "Increases")));
        count("sMiscTrainingSessions", TrainingSessions,
            together(text.reply(0x18d88b, "Training"), plural(text.reply(0x18ae7b, "Session"))));
        constexpr std::array settings{ "sMiscNoviceSkills", "sMiscApprenticeSkills", "sMiscJourneymanSkills",
            "sMiscExpertSkills", "sMiscMasterSkills" };
        const auto ranks = skillRanks(text);
        std::array<int, settings.size()> totals{};
        for (const auto& row : characterSkills(world))
            ++totals[skillRank(row)];
        for (std::size_t i = 0; i < totals.size(); ++i)
            add(settings[i], totals[i], together(ranks[i], menu.string("_skills")));

        separate();
        const auto* combat = MWMechanics::combatService(world);
        const auto* values = combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
        const auto bounty = [&](bool isles) {
            return values && values->mBounty ? ESM4::queryCrimeBounty(*values->mBounty, true, isles) : 0.f;
        };
        const auto bountyWord = text.bounty();
        add("sMiscBounty", bounty(false), bountyWord);
        if (store.findEsm4FormKey("SEWorld"))
            add("sMiscSEBounty", bounty(true), {});
        add("sMiscFame", values && values->mReputation ? values->mReputation->mFame : 0, text.reply(0x71f4d, "Fame"));
        add("sMiscInfamy", values && values->mReputation ? values->mReputation->mInfamy : 0, text.reply(0x18d885, "Infamy"));
        separate();
        const auto items = recordWord(menu.string("_buyingitemsat"), "Items");
        const auto stolen = text.topic(0x28ab6, "Stolen");
        count("sMiscDaysJailed", DaysJailed, together(days, text.reply(0xc05c, "Jailed")));
        count("sMiscNumThefts", Thefts, together(items, stolen));
        count("sMiscNumPocketsPicked", PocketsPicked, together(items, text.book(0x2454a, "Pickpocketed")));
        count("sMiscNumTrespasses", Trespasses, plural(text.topic(0xe0, "Trespass"), 2));
        count("sMiscNumAssaults", Assaults, text.book(0x24584, "Assaults"));
        count("sMiscNumMurders", Murders, text.reply(0x300a1, "Murders"));
        count("sMiscNumHorsesStolen", HorsesStolen, together(horses, stolen));
        count("sMiscLargestBounty", LargestBounty, together(text.book(0x6a808, "Largest"), bountyWord));

        separate();
        const auto killed = text.reply(0x8e4dc, "Killed");
        count("sMiscNumKills", CreaturesKilled, together(text.topic(0x22487), killed));
        count("sMiscNumPersonKills", PeopleKilled, together(text.topic(0x38a78, "People"), killed));
        separate();
        count("sMiscNumPlacesDiscovered", PlacesFound, {});
        separate();
        count("sMiscNumLocksPicked", LocksPicked, together(text.reply(0x18d210, "Locks"), text.reply(0x2d765, "Picked")));
        count("sMiscNumPicksBroken", PicksBroken, together(recordWord(textSetting(store, "sNoLockPick"), "Lockpicks"),
            text.reply(0x3574a, "Broken")));
        separate();
        count("sMiscSoulsTrapped", SoulsTrapped, together(text.reply(0x579bd, "Souls"), text.reply(0x94ec9, "Trapped")));
        separate();
        count("sMiscIngredientsEaten", IngredientsEaten, together(menu.string("_ingredients"), text.reply(0x4992d, "Eaten")));
        count("sMiscPotionsMade", PotionsMade, together(menu.string("_potions"), text.reply(0x35f3b, "Made")));
        separate();
        count("sMiscOblivionGatesShut", GatesShut, together(text.reply(0x4d0b6, "Oblivion Gates"), text.topic(0xc1e4, "Shut")));

        separate();
        const auto owned = text.reply(0x280b8, "Owned");
        count("sMiscHorsesOwned", HorsesOwned, together(horses, owned));
        count("sMiscHousesOwned", HousesOwned, together(text.reply(0xa5645, "Houses"), owned));
        count("sMiscStoresInvestedIn", StoresInvestedIn, together(text.hint(0x6ab1b, "Stores"),
            together(text.reply(0x18232, "Invested"), text.topic(0x2c579, "In"))));
        separate();
        const auto books = together(menu.string("_books"), text.reply(0x277ba, "Read"));
        count("sMiscNumBooksRead", BooksRead, books);
        count("sMiscNumSkillBooksRead", SkillBooksLearned, together(skill, books));
        const auto found = recordWord(textSetting(store, "sMiscNumPlacesDiscovered"), "Found");
        count("sMiscArtifactsFound", ArtifactsFound, together(text.topic(0x980c3, "Artifacts"), found));

        separate();
        const auto hours = text.reply(0x4e951, "Hours");
        count("sMiscHoursSlept", HoursSlept, together(hours, text.reply(0x3cd5e, "Slept")));
        count("sMiscHoursWaited", HoursWaited, together(hours, text.reply(0x90cb6, "Waited")));
        separate();
        count("sMiscDaysAsAVampire", DaysAsVampire, together(text.reply(0x31505, "Days as a"), text.topic(0x1d235)));
        count("sMiscPeopleFedOn", PeopleFedOn, together(text.reply(0x5a02a, "Necks"), text.book(0x1c162, "Bitten")));
        separate();
        count("sMiscJokesTold", JokesTold, together(text.reply(0x3de4e, "Jokes"), text.reply(0x35c99, "Told")));
        count("sMiscDiseasesContracted", DiseasesContracted, together(text.reply(0x77c39, "Diseases"),
            text.reply(0x981a1, "Contracted")));
        separate();
        const auto* root = text.record<ESM4::Ingredient>(0x4e940);
        count("sMiscNirnrootsFound", NirnrootsFound, root ? together(plural(root->mFullName), found) : std::string{});
        separate();
        return rows;
    }
}
