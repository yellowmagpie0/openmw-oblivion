#include "playerstatistics.hpp"

#include "characterdata.hpp"
#include "questguidance.hpp"

#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadlscr.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>

#include <algorithm>
#include <array>
#include <cctype>

namespace Oblivion::Ui
{
    namespace
    {
        // Most sMisc settings have no DATA in the base master. Use the winning
        // setting when supplied by a plugin. Otherwise only return words present
        // in installed text. The lookup keys themselves are never displayed.
        std::string word(std::string_view source, std::string_view key)
        {
            const auto boundary = [](unsigned char c) { return c < 128 && !std::isalnum(c); };
            for (;;)
            {
                const auto pos = Misc::StringUtils::ciFind(source, key);
                if (pos == std::string_view::npos)
                    return {};
                const auto end = pos + key.size();
                if ((pos == 0 || boundary(source[pos - 1])) && (end == source.size() || boundary(source[end])))
                {
                    std::string result(source.substr(pos, key.size()));
                    result[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(result[0])));
                    return result;
                }
                source.remove_prefix(end);
            }
        }

        std::string together(std::string first, const std::string& second)
        {
            if (first.empty() || second.empty())
                return {};
            return first + ' ' + second;
        }

        struct Labels
        {
            const MWWorld::ESMStore& mStore;

            template<class T>
            const T* record(unsigned id) const
            {
                const auto* value = mStore.search<T>(ESM::FormKey::content("Oblivion.esm", id));
                return value && !(value->mFlags & ESM4::Rec_Deleted) ? value : nullptr;
            }

            std::string topic(unsigned id, std::string_view key = {}) const
            {
                if (const auto* topic = record<ESM4::Dialogue>(id))
                    return key.empty() ? topic->mTopicName : word(topic->mTopicName, key);
                return {};
            }

            std::string reply(unsigned id, std::string_view key) const
            {
                if (const auto* info = record<ESM4::DialogInfo>(id))
                    for (const auto& response : info->mResponses)
                        if (auto label = word(response.mText, key); !label.empty())
                            return label;
                return {};
            }

            std::string hint(unsigned id, std::string_view key) const
            {
                if (const auto* screen = record<ESM4::LoadScreen>(id))
                    return word(screen->mDescription, key);
                return {};
            }

            std::string bounty() const
            {
                const auto* note = record<ESM4::Book>(0xb073d);
                return note ? word(note->mFullName, "Bounty") : std::string{};
            }
        };
    }

    std::string crimeMessage(const MWWorld::ESMStore& store, int bounty)
    {
        if (auto message = textSetting(store, "sCrimeMessage"); !message.empty())
            return message;
        auto label = textSetting(store, "sMiscBounty");
        if (label.empty())
        {
            label = Labels{ store }.bounty();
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
        const Labels text{ store };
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

        const auto days = text.topic(0x1524e, "Days");
        const auto quests = text.reply(0x2b6f4, "Quests");
        const auto journal = MWWorld::getOblivionJournal(world);
        const auto finished = std::ranges::count(journal, true, &MWWorld::OblivionJournalQuest::mFinished);
        add("sMiscGameDaysPlayed", world.getTimeStamp().getDay(), together(days, text.reply(0x5d50a, "Played")));
        add("sMiscActiveQuests", journal.size() - finished, together(text.reply(0x910fa, "Active"), quests));
        add("sMiscQuestsCompleted", finished, together(quests, text.reply(0x2acbf, "Completed")));

        auto skill = menu.string("_skill");
        if (skill.ends_with(':'))
            skill.pop_back();
        count("sMiscSkillAdvances", SkillIncreases, together(skill, text.reply(0x1cf36, "Advances")));
        count("sMiscTrainingSessions", TrainingSessions, menu.string("_train"));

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
        count("sMiscDaysJailed", DaysJailed, together(days, text.reply(0xc05c, "Jailed")));
        count("sMiscNumThefts", Thefts, text.topic(0x2a339));
        count("sMiscNumPocketsPicked", PocketsPicked, text.topic(0xe3));
        count("sMiscNumTrespasses", Trespasses, text.topic(0xe0));
        count("sMiscNumAssaults", Assaults, text.topic(0xe4));
        count("sMiscNumMurders", Murders, text.topic(0xe5));
        const auto horses = text.reply(0x29fc5, "Horses");
        count("sMiscNumHorsesStolen", HorsesStolen, together(horses, text.topic(0x28ab6, "Stolen")));
        count("sMiscLargestBounty", LargestBounty, together(text.reply(0x400e2, "Highest"), bountyWord));

        const auto killed = text.reply(0x8e4dc, "Killed");
        count("sMiscNumKills", CreaturesKilled, together(text.topic(0x22487), killed));
        count("sMiscNumPersonKills", PeopleKilled, together(text.topic(0x38a78, "People"), killed));
        count("sMiscNumPlacesDiscovered", PlacesFound, {});
        count("sMiscNumLocksPicked", LocksPicked, together(text.reply(0x18d210, "Locks"), text.reply(0x2d765, "Picked")));
        count("sMiscNumPicksBroken", PicksBroken, together(word(textSetting(store, "sNoLockPick"), "Lockpicks"),
            text.reply(0x3574a, "Broken")));
        count("sMiscSoulsTrapped", SoulsTrapped, together(text.reply(0x579bd, "Souls"), text.reply(0x94ec9, "Trapped")));
        count("sMiscIngredientsEaten", IngredientsEaten, together(menu.string("_ingredients"), text.reply(0x4992d, "Eaten")));
        count("sMiscPotionsMade", PotionsMade, together(menu.string("_potions"), text.reply(0x35f3b, "Made")));
        count("sMiscOblivionGatesShut", GatesShut, together(text.reply(0x4d0b6, "Oblivion Gates"), text.topic(0xc1e4, "Shut")));

        const auto owned = text.reply(0x280b8, "Owned");
        count("sMiscHorsesOwned", HorsesOwned, together(horses, owned));
        count("sMiscHousesOwned", HousesOwned, together(text.reply(0xa5645, "Houses"), owned));
        count("sMiscStoresInvestedIn", StoresInvestedIn, together(text.hint(0x6ab1b, "Stores"),
            together(text.reply(0x18232, "Invested"), text.topic(0x2c579, "In"))));
        const auto books = together(menu.string("_books"), text.reply(0x277ba, "Read"));
        count("sMiscNumBooksRead", BooksRead, books);
        count("sMiscNumSkillBooksRead", SkillBooksLearned, together(skill, books));
        const auto found = word(textSetting(store, "sMiscNumPlacesDiscovered"), "Found");
        count("sMiscArtifactsFound", ArtifactsFound, together(text.topic(0x980c3, "Artifacts"), found));

        const auto hours = text.reply(0x4e951, "Hours");
        count("sMiscHoursSlept", HoursSlept, together(hours, text.reply(0x3cd5e, "Slept")));
        count("sMiscHoursWaited", HoursWaited, together(hours, text.reply(0x90cb6, "Waited")));
        count("sMiscDaysAsAVampire", DaysAsVampire, together(text.topic(0x1d235), days));
        count("sMiscPeopleFedOn", PeopleFedOn, together(text.topic(0x38a78, "People"),
            together(text.reply(0x545f9, "Fed"), text.topic(0x22b61, "On"))));
        count("sMiscJokesTold", JokesTold, together(text.reply(0x3de4e, "Jokes"), text.reply(0x35c99, "Told")));
        count("sMiscDiseasesContracted", DiseasesContracted, together(text.reply(0x77c39, "Diseases"),
            text.reply(0x981a1, "Contracted")));
        const auto* root = text.record<ESM4::Ingredient>(0x4e940);
        count("sMiscNirnrootsFound", NirnrootsFound, root ? together(root->mFullName, found) : std::string{});

        constexpr std::array settings{ "sMiscNoviceSkills", "sMiscApprenticeSkills", "sMiscJourneymanSkills",
            "sMiscExpertSkills", "sMiscMasterSkills" };
        const std::array ranks{ text.hint(0x6ab1c, "Novice"), text.reply(0x1badc, "Apprentice"),
            text.reply(0x1bada, "Journeyman"), text.hint(0x6ab1a, "Expert"), text.hint(0x6ab1b, "Master") };
        std::array<int, settings.size()> totals{};
        for (const auto& row : characterSkills(world))
            ++totals[std::clamp(row.mBase, 0, 100) / 25];
        for (std::size_t i = 0; i < totals.size(); ++i)
            add(settings[i], totals[i], together(ranks[i], menu.string("_skills")));
        return rows;
    }
}
