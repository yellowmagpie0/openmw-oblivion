#include "classprojection.hpp"
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/rules/characterdefaults.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionskilltraining.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <components/esm4/loadnpc.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include "oblivionactorstats.hpp"
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/esm4/loadbook.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <components/debug/debuglog.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/skilltraining.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>

namespace MWWorld
{
    namespace
    {
        struct SkillContext
        {
            const ESM4::Skill* mDefinition;
            ESM4::SkillTrainingSettings mSettings;
            bool mMajor, mSpecialized;
        };

        SkillContext skillContext(const ESMStore& store, const Ptr& player, unsigned skill)
        {
            if (!ESM4::AV::isSkill(skill) || player.isEmpty())
                throw std::invalid_argument("invalid native Player skill");
            const ESM4::Skill* definition = nullptr;
            for (const auto& entry : store.get<ESM4::Skill>())
            {
                const auto* winning = store.get<ESM4::Skill>().search(entry.mId);
                if (winning && winning->mData && winning->mData->mActorValue == skill)
                {
                    if (definition && definition != winning)
                        throw std::invalid_argument("ambiguous native skill definition");
                    definition = winning;
                }
            }
            if (!definition || definition->mData->mGoverningAttribute >= ESM4::AV::AttributeCount
                || definition->mData->mSpecialization >= ESM4::AV::SkillCount / ESM4::AV::SkillsPerSpecialization)
                throw std::invalid_argument("native skill progression requires a valid winning skill definition");
            ESM4::SkillTrainingSettings settings;
            const std::array settingNames{"fSkillUseFactor", "fSkillUseExp", "fSkillUseMajorMult",
                "fSkillUseMinorMult", "fSkillUseSpecMult"};
            const std::array settingTargets{&settings.mFactor, &settings.mExponent, &settings.mMajorMultiplier,
                &settings.mMinorMultiplier, &settings.mSpecializationMultiplier};
            std::uint32_t temporaryClass = ESM4::DefaultTemporaryClass;
            for (const auto& entry : store.get<ESM4::GameSetting>())
            {
                const auto* winning = store.get<ESM4::GameSetting>().search(entry.mId);
                if (!winning) continue;
                for (std::size_t i = 0; i < settingNames.size(); ++i)
                    if (Misc::StringUtils::ciEqual(winning->mEditorId, settingNames[i]))
                    {
                        const auto* value = std::get_if<float>(&winning->mData);
                        if (!value) throw std::invalid_argument("native skill experience setting must be float");
                        *settingTargets[i] = *value;
                    }
                if (Misc::StringUtils::ciEqual(winning->mEditorId, ESM4::TemporaryClassSetting))
                {
                    const auto* value = std::get_if<std::int32_t>(&winning->mData);
                    if (!value) throw std::invalid_argument("native temporary class setting must be integer");
                    temporaryClass = std::bit_cast<std::uint32_t>(*value);
                }
            }
            const auto classId = player.get<ESM::NPC>()->mBase->mClass;
            const auto temporaryId = store.resolveEsm4RuntimeFormId(temporaryClass);
            bool major = false, specialized = false;
            if (!temporaryId || classId != ESM::RefId(*temporaryId))
            {
                if (const auto* characterClass = store.get<ESM4::Class>().search(classId))
                {
                    major = std::find(characterClass->mData.mMajorSkills.begin(),
                        characterClass->mData.mMajorSkills.end(), skill) != characterClass->mData.mMajorSkills.end();
                    specialized = characterClass->mData.mSpecialization == definition->mData->mSpecialization;
                }
                else
                {
                    const auto* custom = store.get<ESM::Class>().find(classId);
                    const auto& skillId = oblivionSkillIds()[ESM4::AV::skillIndex(skill)];
                    MWWorld::visitOblivionMajors(custom->mData.mSkills,
                        [&](std::size_t, const ESM::RefId& id) { major |= id == skillId; });
                    specialized = static_cast<std::uint32_t>(custom->mData.mSpecialization) == definition->mData->mSpecialization;
                }
            }
            return {definition, settings, major, specialized};
        }
    }

    float oblivionPlayerSkillProgressRequirement(const ESMStore& store, const Ptr& player, unsigned skill)
    {
        const auto context = skillContext(store, player, skill);
        const auto& stat
            = player.getClass().getNpcStats(player).getSkill(oblivionSkillIds()[ESM4::AV::skillIndex(skill)]);
        return ESM4::skillExperienceRequirement(stat.getBase(), context.mMajor, context.mSpecialized, context.mSettings);
    }

    bool advanceOblivionPlayerLevel(World& world, std::span<const ESM::Attribute::AttributeID> choices)
    {
        const auto player = world.getPlayerPtr();
        auto& stats = player.getClass().getNpcStats(player);
        const auto& store = world.getStore();
        const auto& settings = store.get<ESM::GameSetting>();
        const int threshold = settings.find("iLevelUpTotal")->mValue.getInteger();
        if (threshold <= 0 || stats.getLevelProgress() < threshold || stats.isDead())
            return false;

        std::size_t available = 0;
        for (const auto& attribute : store.get<ESM::Attribute>())
            available += stats.getAttribute(attribute.mId).getBase() < ESM4::AttributeCap;
        constexpr std::size_t maxAttributeChoices = 3;
        if (choices.size() != std::min(maxAttributeChoices, static_cast<std::size_t>(available)))
            return false;

        std::vector<ESM4::ActorBaseValueSet> changes;
        int endurance = static_cast<int>(stats.getAttribute(ESM::Attribute::Endurance).getBase());
        for (const auto& choice : choices)
        {
            const int index = ESM::Attribute::refIdToIndex(choice);
            if (index < 0 || index >= ESM4::AV::AttributeCount
                || std::count(choices.begin(), choices.end(), choice) != 1)
                return false;
            const int base = static_cast<int>(stats.getAttribute(choice).getBase());
            if (base >= ESM4::AttributeCap)
                return false;
            const int value = std::min(ESM4::AttributeCap, base + stats.getLevelupAttributeMultiplier(choice));
            changes.push_back({ static_cast<std::uint8_t>(index), value });
            if (choice == ESM::Attribute::Endurance)
                endurance = value;
        }
        auto* combat = MWMechanics::combatService(world);
        const auto* values = combat->findActorValues(ESM::FormKey::dynamic("player", 1));
        if (!values || !values->mPlayerFormValues)
            return false;
        const double health = (*values->mPlayerFormValues)[0]
            + double(endurance) * settings.find("fStatsHealthLevelMult")->mValue.getFloat();
        if (!std::isfinite(health) || health < std::numeric_limits<std::int32_t>::min()
            || health > std::numeric_limits<std::int32_t>::max())
            return false;
        changes.push_back({ ESM4::AV::Health, static_cast<std::int32_t>(health) });
        combat->setPlayerBaseValues(world.getPlayer(), changes, resolveOblivionPlayerDynamicBaseSettings(store));
        stats.setLevelProgress(stats.getLevelProgress() - threshold);
        for (const auto& attribute : store.get<ESM::Attribute>())
            stats.setSkillIncreasesForAttribute(attribute.mId, 0);
        for (int i = 0; i < 3; ++i)
            stats.setSkillIncreasesForSpecialization(static_cast<ESM::Class::Specialization>(i), 0);
        stats.setLevel(stats.getLevel() + 1);
        if (auto* state = activeSnapshot(world))
            state->mPlayer.mActorValues.erase(ESM4::TrainingCountKey);
        Log(Debug::Info) << "Native player level advanced: level=" << stats.getLevel()
                         << " remaining=" << stats.getLevelProgress();
        return true;
    }

    void World::Game::usePlayerSkill(World& gameWorld, unsigned skill, unsigned usage, float scale)
    {
        const auto context = skillContext(gameWorld.mStore, gameWorld.getPlayerPtr(), skill);
        if (usage >= 2 || !std::isfinite(scale) || scale < 0.f)
            throw std::invalid_argument("invalid native skill use");
        const float experience = context.mDefinition->mData->mUseValues[usage] * scale;
        MWWorld::Game::updatePlayerSkill(gameWorld, skill, 0, experience);
    }

    bool World::Game::readSkillBook(World& gameWorld, const Ptr& book)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || book.isEmpty()
            || (book.getType() != ESM::REC_BOOK && book.getType() != ESM::REC_BOOK4)) return false;
        constexpr int noBookSkill = -1;
        const auto* definition = gameWorld.mStore.get<ESM4::Book>().search(book.getCellRef().getRefId());
        if (!definition || (definition->mFlags & ESM4::Rec_Deleted) || definition->mData.bookSkill < noBookSkill
            || definition->mData.bookSkill >= ESM4::AV::SkillCount)
            return false;
        const auto key = gameWorld.mStore.get<ESM4::Book>().findFormKey(book.getCellRef().getRefId());
        if (!key || !key->isContent()) return false;
        if (const auto* winner = gameWorld.mStore.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_BOOK)) return false;
        if (definition->mData.bookSkill == noBookSkill)
        {
            if (definition->mData.flags & ESM4::Book::Flag_Scroll) return false;
            auto* combat = MWMechanics::combatService(gameWorld);
            if (!combat || gameWorld.getPlayerPtr().isEmpty()
                || !combat->findActorValues(ESM::FormKey::dynamic("player", 1)))
                throw std::invalid_argument("native book reading requires Player actor values");
            gameWorld.ensureActiveSnapshot();
            auto counters = activeSnapshot(gameWorld)->mPlayer.mActorValues;
            auto& reads = counters[ESM4::playerMiscStatKey(ESM4::MiscStat::BooksRead)];
            reads = ESM4::addPlayerMiscStat(ESM4::playerMiscStatValue(reads), 1);
            const auto total = reads;
            // Ordinary books count each actual read without teaching a skill
            // or entering the once-per-base skill-book award history.
            activeSnapshot(gameWorld)->mPlayer.mActorValues.swap(counters);
            Log(Debug::Info) << "M16 ordinary book read: book=" << key->serialize() << " total=" << total;
            return true;
        }
        MWWorld::Game::updatePlayerSkill(gameWorld, ESM4::AV::skillId(definition->mData.bookSkill), 1, 0.f, *key);
        return true;
    }

    void validateOblivionAwardedSkillBooks(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& key : state.mPlayer.mAwardedSkillBooks)
        {
            const auto* book = store.get<ESM4::Book>().search(key);
            const auto* winner = store.getFormKeyIndex().winner(key);
            if (!book || (book->mFlags & ESM4::Rec_Deleted) || book->mData.bookSkill < 0
                || book->mData.bookSkill >= ESM4::AV::SkillCount
                || (winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_BOOK)))
                throw std::invalid_argument("awarded native skill book no longer resolves");
        }
    }

    static void applyPlayerSkill(World& gameWorld, unsigned skill, std::int32_t count, float experience,
        const ESM::FormKey& skillBook, InventoryStore::PreparedItemRemoval* payment)
    {
        auto* combat = MWMechanics::combatService(gameWorld);
        const auto player = gameWorld.getPlayerPtr();
        if (!combat || player.isEmpty() || !combat->findActorValues(ESM::FormKey::dynamic("player", 1)))
            throw std::invalid_argument("native skill progression requires Player actor values");
        const auto context = skillContext(gameWorld.getStore(), player, skill);
        auto& stats = player.getClass().getNpcStats(player);
        auto& sharedSkill = stats.getSkill(oblivionSkillIds()[ESM4::AV::skillIndex(skill)]);
        const auto base = combat->getPlayerBaseValue(skill);
        const bool readingBook = !skillBook.isNull();
        const bool ordinaryUse = !readingBook && count == 0;
        if (readingBook && (!skillBook.isContent() || count != 1 || experience != 0.f))
            throw std::invalid_argument("invalid native skill-book reward request");
        const bool exhausted = readingBook && activeSnapshot(gameWorld)
            && activeSnapshot(gameWorld)->mPlayer.mAwardedSkillBooks.contains(skillBook);
        const auto training = readingBook
            ? exhausted ? ESM4::ScriptedSkillTraining{base, sharedSkill.getProgress()}
                        : ESM4::trainBookSkill(base, sharedSkill.getProgress())
            : count != 0
            ? ESM4::trainScriptedSkill(base, sharedSkill.getProgress(), count,
                context.mMajor, context.mSpecialized, context.mSettings)
            : ESM4::trainUsedSkill(base, sharedSkill.getProgress(), experience,
                context.mMajor, context.mSpecialized, context.mSettings);
        if (!readingBook && training.mBase == base && training.mExperience == sharedSkill.getProgress()) return;
        count = training.mBase - base;
        const std::array attributes{ESM::Attribute::Strength, ESM::Attribute::Intelligence, ESM::Attribute::Willpower,
            ESM::Attribute::Agility, ESM::Attribute::Speed, ESM::Attribute::Endurance,
            ESM::Attribute::Personality, ESM::Attribute::Luck};
        const auto attribute = attributes[context.mDefinition->mData->mGoverningAttribute];
        const auto specialization = static_cast<ESM::Class::Specialization>(context.mDefinition->mData->mSpecialization);
        const auto addCount = [count](int value) {
            return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(value)
                + static_cast<std::uint32_t>(count));
        };
        const int attributeCount = addCount(stats.getSkillIncreasesForAttribute(attribute));
        const int previousProgress = stats.getLevelProgress();
        const int majorCount = context.mMajor ? addCount(previousProgress) : previousProgress;
        const auto specializationCount = static_cast<std::uint8_t>(
            static_cast<std::uint32_t>(stats.getSkillIncreasesForSpecialization(specialization))
            + static_cast<std::uint32_t>(count));
        auto counters = activeSnapshot(gameWorld)->mPlayer.mActorValues;
        if (payment)
        {
            if (count != 1 || !payment->isValid())
                throw std::logic_error("TES4 lesson changed during purchase");
            counters[ESM4::TrainingCountKey] = ESM4::lessonsTaken(activeSnapshot(gameWorld)->mPlayer) + 1;
        }
        if ((ordinaryUse || payment) && count > 0)
        {
            auto& increases = counters[ESM4::playerMiscStatKey(ESM4::MiscStat::SkillIncreases)];
            increases = ESM4::addPlayerMiscStat(ESM4::playerMiscStatValue(increases), count);
        }
        // Prepare all allocations before native skill publication. The history
        // is by book base, independently of the placed reference or container.
        std::set<ESM::FormKey> awardedBooks;
        if (readingBook)
        {
            awardedBooks = activeSnapshot(gameWorld)->mPlayer.mAwardedSkillBooks;
            const auto increment = [&](int index) {
                auto& value = counters[ESM4::playerMiscStatKey(index)];
                value = ESM4::addPlayerMiscStat(ESM4::playerMiscStatValue(value), 1);
            };
            increment(ESM4::MiscStat::BooksRead); // Every actual read, including repeats and skill100.
            if (count != 0)
            {
                awardedBooks.insert(skillBook);
                increment(ESM4::MiscStat::SkillBooksLearned); // Learned skill books.
                increment(ESM4::MiscStat::SkillIncreases);  // Actual skill increases, not scripted ModPCSkill.
            }
        }
        auto& advances = counters["skill_advances." + std::to_string(skill)];
        if (!std::isfinite(advances) || advances < 0 || advances > std::numeric_limits<std::uint32_t>::max()
            || std::trunc(advances) != advances)
            throw std::invalid_argument("invalid native per-skill advancement count");
        advances = static_cast<std::uint32_t>(advances) + static_cast<std::uint32_t>(count);
        if (count != 0 && !MWWorld::Game::executeActorValueCommand(gameWorld, player, skill, ESM4::ActorValueCommand::Set,
                ESM4::ActorValueCommandSource::Script, training.mBase))
            throw std::invalid_argument("native skill training publication failed");
        stats.setSkillIncreasesForAttribute(attribute, attributeCount);
        stats.setSkillIncreasesForSpecialization(specialization, specializationCount);
        stats.setLevelProgress(majorCount);
        sharedSkill.setProgress(training.mExperience);
        activeSnapshot(gameWorld)->mPlayer.mActorValues.swap(counters);
        if (readingBook)
        {
            activeSnapshot(gameWorld)->mVersion = ESM4::CurrentRuntimeStateVersion;
            activeSnapshot(gameWorld)->mPlayer.mAwardedSkillBooks.swap(awardedBooks);
            Log(Debug::Info) << "M16 skill book read: book=" << skillBook.serialize()
                << " skill=" << skill << " awarded=" << (count ? "true" : "false")
                << " base=" << training.mBase << " experience=" << training.mExperience;
        }
        if (payment)
        {
            if (!payment->commit())
                throw std::logic_error("Prepared TES4 training payment changed during publication");
            payment->notify();
        }
        if (count > 0)
            Oblivion::notifySkillChange(*context.mDefinition, base, training.mBase);
        if (majorCount > previousProgress)
        {
            const auto* threshold = gameWorld.getStore().get<ESM::GameSetting>().search("iLevelUpTotal");
            if (threshold && previousProgress < threshold->mValue.getInteger()
                && majorCount >= threshold->mValue.getInteger())
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    windows->messageBox("#{sMeditate}");
        }
    }

    void World::Game::updatePlayerSkill(World& gameWorld, unsigned skill, std::int32_t count, float experience,
        const ESM::FormKey& skillBook)
    {
        gameWorld.ensureActiveSnapshot();
        applyPlayerSkill(gameWorld, skill, count, experience, skillBook, nullptr);
    }

    std::optional<ESM4::TrainingOffer> trainingOffer(World& world, const Ptr& trainer)
    {
        const auto* state = activeSnapshot(world);
        if (!state || trainer.isEmpty() || trainer.getType() != ESM::REC_NPC_4
            || trainer.getClass().getCreatureStats(trainer).isDead())
            return std::nullopt;
        const auto& data = trainer.get<ESM4::Npc>()->mBase->mAIData;
        if (!(data.aiFlags & ESM::NPC::Training) || data.trainLevel == 0 || data.trainSkill >= ESM4::AV::SkillCount)
            return std::nullopt;
        const auto player = world.getPlayerPtr();
        const auto& stats = player.getClass().getNpcStats(player);
        const int base = static_cast<int>(stats.getSkill(oblivionSkillIds()[data.trainSkill]).getBase());
        const int gold = player.getClass().getInventoryStore(player).count(ContainerStore::sGoldId);
        return ESM4::TrainingOffer{ ESM4::AV::skillId(data.trainSkill), data.trainLevel, base,
            ESM4::lessonsTaken(state->mPlayer), gold };
    }

    bool buyTraining(World& world, const Ptr& trainer, const ESM4::TrainingOffer& offer)
    {
        if (!offer.available() || trainingOffer(world, trainer) != offer)
            return false;
        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto payment = inventory.prepareItemRemoval(ContainerStore::sGoldId, offer.price());
        if (payment->getCount() != offer.price())
            return false;
        applyPlayerSkill(world, offer.mSkill, 1, 0.f, {}, payment.get());
        Log(Debug::Info) << "TES4 training purchased: skill=" << offer.mSkill << " base=" << offer.mBase + 1
                         << " lessons=" << offer.mLessons + 1 << " cost=" << offer.price();
        return true;
    }
}
