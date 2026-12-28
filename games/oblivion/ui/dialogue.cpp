#include <apps/openmw/mwdialogue/dialoguemanagerimp.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/dialogue.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loadinfo.hpp>

#include <set>

#include "dialogue.hpp"
#include "preferences.hpp"
#include "windows.hpp"

namespace Oblivion
{
    namespace
    {
        const ESM4::Dialogue* nativeKnownTopic(const MWWorld::ESMStore& store, const ESM::RefId& id)
        {
            if (!id.getIf<ESM::FormId>()) return nullptr;
            const auto* topic = store.get<ESM4::Dialogue>().search(id);
            return topic && !(topic->mFlags & ESM4::Rec_Deleted) ? topic : nullptr;
        }

        // INFOGENERAL is a conversation record. Its menu entry is available
        // per speaker, independently of topics learned through AddTopic.
        const ESM4::Dialogue* rumorTopic(const MWWorld::ESMStore& store,
            const MWWorld::OblivionScriptManager& scripts, const MWWorld::Ptr& actor)
        {
            const auto key = store.findEsm4FormKey("INFOGENERAL");
            if (!key || actor.getType() != ESM::REC_NPC_4 || scripts.hasNoRumors(actor.getCellRef().getFormKey()))
                return nullptr;
            const auto* topic = store.search<ESM4::Dialogue>(*key);
            if (!topic || topic->mFlags & ESM4::Rec_Deleted || topic->mTopicName.empty()
                || topic->mDialType != ESM4::DTYP_Conversation)
                return nullptr;
            return topic;
        }

    }

    bool playMenuResponse(const MWWorld::Ptr& speaker, std::string_view topic, bool showText)
    {
        return playMenuResponse(speaker, topic, showText, nullptr);
    }

    bool playMenuResponse(const MWWorld::Ptr& speaker, std::string_view topic, bool showText, std::string* subtitle)
    {
        auto& env = MWBase::Environment::get();
        auto* world = dynamic_cast<MWWorld::World*>(env.getWorldOrNull());
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        if (speaker.isEmpty() || !scripts)
            return false;
        const auto key = world->getStore().findEsm4FormKey(topic);
        const auto selected = key ? scripts->selectNativeDialogueInfo(*key, speaker, world->getPlayerPtr()) : std::nullopt;
        const auto* info = selected ? world->getStore().search<ESM4::DialogInfo>(*selected) : nullptr;
        if (!info || info->mResponses.empty())
            return false;
        const auto files = scripts->menuVoiceFiles(*selected, speaker);
        if (!files.empty())
        {
            env.getSoundManager()->stopSay(speaker);
            env.getSoundManager()->say(speaker, VFS::Path::Normalized(files.front()));
        }
        if (files.empty() || showText || Ui::dialogueSubtitles())
        {
            if (subtitle)
                *subtitle = info->mResponses.front().mText;
            else
            {
                const double duration = files.empty() ? 0
                    : env.getSoundManager()->getSoundFileDuration(VFS::Path::Normalized(files.front()));
                showSubtitle(info->mResponses.front().mText, duration, true);
            }
        }
        return true;
    }

    class Dialogue final : public MWDialogue::DialogueManager
    {
        // Only live while pushGuiMode opens a conversation synchronously.
        std::optional<std::pair<MWWorld::Ptr, ESM::FormKey>> mScriptedStart;
        std::set<ESM::RefId> mHeardTopics;
        bool executeNativeDialogue(const ESM::FormKey& info, ResponseCallback* callback);
        bool acceptsTopic(const MWWorld::ESMStore& store, const ESM::RefId& id) const override
        {
            return nativeKnownTopic(store, id) != nullptr;
        }

    public:
        using DialogueManager::DialogueManager;
        bool startDialogue(const MWWorld::Ptr& actor, ResponseCallback* callback) override;
        bool startScriptedDialogue(const MWWorld::Ptr& actor, const ESM::FormKey& topic) override;
        std::list<std::string> getAvailableTopics() override;
        int getTopicFlag(const ESM::RefId& id) const override
        {
            if (!mLinkedDialogue)
                return DialogueManager::getTopicFlag(id);
            return mHeardTopics.contains(id) ? Exhausted : 0;
        }
        void keywordSelected(std::string_view keyword, ResponseCallback* callback) override;
        void questionAnswered(int answer, ResponseCallback* callback) override;
        bool checkServiceRefused(ResponseCallback* callback, ServiceType service) override;
    };

    std::unique_ptr<MWDialogue::DialogueManager> createDialogueManager(
        const Compiler::Extensions& extensions, Translation::Storage& translation)
    {
        return std::make_unique<Dialogue>(extensions, translation);
    }

    bool Dialogue::startScriptedDialogue(const MWWorld::Ptr& actor, const ESM::FormKey& topic)
    {
        requireMutableRuntime();
        const RuntimeCall call(mActiveCalls);
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        if (!scripts
            || actor.isEmpty() || actor.getClass().getCreatureStats(actor).isDead() || mScriptedStart
            || !scripts->selectNativeDialogueInfo(topic, actor, world->getPlayerPtr()))
            return false;
        mScriptedStart.emplace(actor, topic);
        struct Reset
        {
            decltype(mScriptedStart)& mPending;
            ~Reset() { mPending.reset(); }
        } reset{mScriptedStart};
        MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_Dialogue, actor);
        return true;
    }

    bool Dialogue::startDialogue(const MWWorld::Ptr& actor, ResponseCallback* callback)
    {
        requireMutableRuntime();
        const RuntimeCall call(mActiveCalls);
        const auto scriptedStart = std::exchange(mScriptedStart, std::nullopt);
        if (!prepareDialogue(actor))
            return false;
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        const auto greeting = scriptedStart && scriptedStart->first == actor
            ? std::optional(scriptedStart->second)
            : world ? world->getStore().findEsm4FormKey("GREETING") : std::nullopt;
        const auto info = scripts && greeting
            ? scripts->selectNativeDialogueInfo(*greeting, actor, world->getPlayerPtr()) : std::nullopt;
        if (!info) return false;
        mLinkedDialogue = true;
        if (!executeNativeDialogue(*info, callback))
        {
            mLinkedDialogue = false;
            return false;
        }
        scripts->markTalkedToPlayer(actor.getCellRef().getFormKey());
        return true;
    }

    bool Dialogue::executeNativeDialogue(const ESM::FormKey& key, ResponseCallback* callback)
    {
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        const auto* info = world ? world->getStore().search<ESM4::DialogInfo>(key) : nullptr;
        if (!mLinkedDialogue || !callback || !scripts || !info || mActor.isEmpty()) return false;
        // Explicit linked choices remain forced questions. Ordinary responses
        // return to the learned-topic list and permit leaving the conversation.
        const auto responses = info->mResponses;
        const auto flags = info->mInfoFlags;
        const auto links = info->mChoiceTopics;
        const auto addedTopics = info->mAddedTopics;
        const auto speaker = mActor;
        const auto epoch = mRestoreEpoch;
        const auto unchanged = [&] { return mRestoreEpoch == epoch && mLinkedDialogue && mActor == speaker; };
        const bool immediate = flags & ESM4::INFO_RunImmediately;
        if (immediate)
        {
            if (world->getScriptsEnabled()) scripts->dispatchDialogueResult(key, 0, speaker);
            if (!unchanged()) return false;
            if (!(flags & ESM4::INFO_InfoRefusal)) scripts->markSpokenDialogueInfo(key);
        }
        for (const auto& response : responses)
        {
            callback->addResponse({}, response.mText);
            if (!unchanged()) return false;
        }
        if (!immediate)
        {
            scripts->dispatchDialogueResponseResult(key, speaker);
            if (!unchanged()) return false;
        }
        // INFO NAME entries teach the Player subjects independently of a
        // result script's AddTopic commands. Use the same knowledge owner and
        // DIAS persistence as scripted topics; do not attach knowledge to the
        // speaker or treat it as another forced choice. Resolve every winning
        // record before changing knowledge.
        std::vector<std::pair<ESM::FormKey, ESM::RefId>> learnedTopics;
        learnedTopics.reserve(addedTopics.size());
        for (const auto& topicKey : addedTopics)
        {
            const auto* topic = world->getStore().search<ESM4::Dialogue>(topicKey);
            if (!topic || (topic->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Native dialogue added topic has no winning record: " + topicKey.serialize());
            learnedTopics.emplace_back(topicKey, ESM::RefId(topic->mId));
        }
        for (const auto& [topicKey, id] : learnedTopics)
        {
            const bool newlyKnown = !mKnownTopics.contains(id);
            addTopic(id);
            Log(Debug::Info) << "Native dialogue added topic: info=" << key.serialize()
                << " topic=" << topicKey.serialize() << " new=" << int(newlyKnown);
        }
        // Result scripts can change the conditions of the next offered topics.
        // Resolve them once, after the result, and retain each selected INFO.
        std::vector<std::pair<std::string, int>> choices;
        std::map<int, ESM::FormKey> infos;
        int serial = mLinkedChoiceSerial;
        if (!(flags & ESM4::INFO_Goodbye))
            for (const auto& topicKey : links)
            {
                const auto* topic = world->getStore().search<ESM4::Dialogue>(topicKey);
                if (!topic || topic->mTopicName.empty())
                    throw std::runtime_error("Native dialogue choice has no topic text: " + topicKey.serialize());
                const auto selected = scripts->selectNativeDialogueInfo(topicKey, speaker, world->getPlayerPtr());
                if (!selected) continue;
                if (serial == std::numeric_limits<int>::max())
                    throw std::length_error("Native dialogue choice ID limit reached");
                const int id = ++serial;
                choices.emplace_back(topic->mTopicName, id);
                infos.emplace(id, *selected);
            }
        // The response can exhaust all its linked choices when their conditions change.
        // Publish the empty choice list so the menu returns to ordinary dialogue.
        mChoices.swap(choices);
        mLinkedChoiceInfos.swap(infos);
        mLinkedChoiceSerial = serial;
        mGoodbye = flags & ESM4::INFO_Goodbye;
        mIsInChoice = !mChoices.empty();
        callback->setVoiceFiles(scripts->menuVoiceFiles(key, speaker));
        Log(Debug::Info) << "Native dialogue menu: actor=" << speaker.getCellRef().getFormKey().serialize()
            << " info=" << key.serialize() << " choices=" << mChoices.size() << " goodbye=" << mGoodbye;
        return true;
    }

    std::list<std::string> Dialogue::getAvailableTopics()
    {
        mHeardTopics.clear();
        if (!mLinkedDialogue)
            return DialogueManager::getAvailableTopics();
        requireMutableRuntime();
        std::list<std::string> topics;
        if (mIsInChoice || mGoodbye || mActor.isEmpty()) return topics;
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        if (!scripts) return topics;
        const ESM::FormKeyResolver resolver(world->getContentFiles());
        const auto append = [&](const ESM4::Dialogue& topic) {
            using Status = MWWorld::OblivionScriptManager::TopicStatus;
            const auto status = scripts->dialogueTopicStatus(resolver.toFormKey(topic.mId), mActor, world->getPlayerPtr());
            if (status == Status::Unavailable)
                return;
            if (status == Status::Heard)
                mHeardTopics.insert(ESM::RefId::stringRefId(topic.mTopicName));
            topics.push_back(topic.mTopicName);
        };
        for (const auto& id : mKnownTopics)
            if (const auto* topic = nativeKnownTopic(world->getStore(), id);
                topic && topic->mDialType == ESM4::DTYP_Topic && !topic->mTopicName.empty())
                append(*topic);
        if (const auto* topic = rumorTopic(world->getStore(), *scripts, mActor))
            append(*topic);
        topics.sort(Misc::StringUtils::ciLess);
        return topics;
    }

    void Dialogue::keywordSelected(std::string_view keyword, ResponseCallback* callback)
    {
        if (!mLinkedDialogue)
            return DialogueManager::keywordSelected(keyword, callback);
        requireMutableRuntime();
        const RuntimeCall call(mActiveCalls);
        if (mIsInChoice || mGoodbye || mActor.isEmpty()) return;
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        if (!scripts) return;
        const ESM::FormKeyResolver resolver(world->getContentFiles());
        const auto choose = [&](const ESM4::Dialogue& topic) {
            const auto key = resolver.toFormKey(topic.mId);
            const auto info = scripts->selectNativeDialogueInfo(key, mActor, world->getPlayerPtr());
            if (!info)
                return false;
            // A result script can close the conversation or restore another
            // world. Only mark the surviving speaker after a complete reply.
            if (executeNativeDialogue(*info, callback))
                scripts->markHeardDialogue(mActor, key, *info);
            return true;
        };
        for (const auto& id : mKnownTopics)
            if (const auto* topic = nativeKnownTopic(world->getStore(), id);
                topic && topic->mDialType == ESM4::DTYP_Topic
                && Misc::StringUtils::ciEqual(topic->mTopicName, keyword) && choose(*topic))
                return;
        if (const auto* topic = rumorTopic(world->getStore(), *scripts, mActor);
            topic && Misc::StringUtils::ciEqual(topic->mTopicName, keyword))
            choose(*topic);
    }

    void Dialogue::questionAnswered(int answer, ResponseCallback* callback)
    {
        if (!mLinkedDialogue)
            return DialogueManager::questionAnswered(answer, callback);
        requireMutableRuntime();
        const RuntimeCall call(mActiveCalls);
        const auto found = mLinkedChoiceInfos.find(answer);
        if (found == mLinkedChoiceInfos.end()) return;
        const auto info = found->second;
        mLinkedChoiceInfos.clear();
        mChoices.clear();
        mIsInChoice = false;
        executeNativeDialogue(info, callback);
        return;
    }

    bool Dialogue::checkServiceRefused(ResponseCallback* callback, ServiceType service)
    {
        if (!mLinkedDialogue)
            return DialogueManager::checkServiceRefused(callback, service);
        // WhichServiceMenu uses the TES4 menu indices. The shared service
        // enumeration includes services from a different game.
        int menu;
        switch (service)
        {
            case Barter: menu = 0; break;
            case Spells: menu = 1; break;
            case Training: menu = 2; break;
            case Repair: menu = 3; break;
            case Enchanting: menu = 4; break;
            default: return false;
        }
        requireMutableRuntime();
        const RuntimeCall call(mActiveCalls);
        auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
        const auto topic = world ? world->getStore().findEsm4FormKey("ServiceRefusal") : std::nullopt;
        const auto info = scripts && topic
            ? scripts->selectNativeDialogueInfo(*topic, mActor, world->getPlayerPtr(), menu) : std::nullopt;
        if (!info)
            return false;
        executeNativeDialogue(*info, callback);
        return true;
    }

}
