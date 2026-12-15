#include "oblivionscriptmanager.hpp"

#include "../mwmechanics/oblivionmelee.hpp"
#include "../mwmechanics/oblivionplayerhostility.hpp"
#include "oblivionquestguidance.hpp"

#include <components/settings/values.hpp>
#include <components/esm4/aiconditions.hpp>
#include <components/esm4/cellcondition.hpp>
#include "oblivionactorstats.hpp"
#include "oblivionhealthability.hpp"

#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadench.hpp>
#include "oblivioninteraction.hpp"
#include "oblivionlevelled.hpp"
#include "obliviongate.hpp"
#include "oblivionmaptravel.hpp"
#include <components/esm4/loadlvli.hpp>
#include "oblivioncharactergen.hpp"
#include "obliviondooranimation.hpp"
#include <components/esm4/observation.hpp>
#include <components/esm4/scriptreferenceangle.hpp>
#include <components/esm4/playerfencing.hpp>
#include <components/esm4/playermiscstats.hpp>
#include <components/esm4/playermurderstate.hpp>
#include <components/esm4/dropplacement.hpp>
#include <components/esm4/skilltraining.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadefsh.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadskil.hpp>
#include <components/misc/resourcehelpers.hpp>
#include "oblivioncombatmagic.hpp"
#include "oblivionspelloverrides.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <utility>
#include <sstream>
#include <set>
#include <type_traits>

#include <components/debug/debuglog.hpp>
#include <components/esm4/dialoguevoices.hpp>
#include <components/esm4/idletree.hpp>
#include <components/esm4/runtimereferences.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/weaponpoison.hpp>
#include <components/esm4/loadappa.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loaddial.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadflor.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/obscript/nativevariables.hpp>
#include <components/obscript/builtinreferences.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadpgrd.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadsndr.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/inventorymechanics.hpp>
#include <components/misc/messageformatparser.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include "../mwbase/dialoguemanager.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/soundmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwmechanics/oblivionai.hpp"
#include "../mwmechanics/oblivionscriptlos.hpp"
#include "../mwmechanics/oblivioncombat.hpp"
#include "../mwmechanics/oblivionidle.hpp"
#include "../mwgui/mode.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwphysics/physicssystem.hpp"
#include "../mwrender/esm4npcanimation.hpp"
#include "../mwrender/postprocessor.hpp"
#include "../mwrender/renderingmanager.hpp"
#include "../mwrender/oblivioneffectshader.hpp"
#include "oblivionvisualability.hpp"
#include "../mwsound/sound.hpp"
#include "action.hpp"
#include "oblivionanimatedreference.hpp"
#include "class.hpp"
#include "containerstore.hpp"
#include "esmstore.hpp"
#include "globals.hpp"
#include "globalvariablename.hpp"
#include "oblivionprofileservices.hpp"
#include "scene.hpp"
#include "worldimp.hpp"
#include "weather.hpp"

namespace MWWorld
{
    namespace
    {
        constexpr char SelectedIdleGroup[] = "obscript.selected_idle_group";
        const auto sLadyOfParanoia = ESM::FormKey::content("oblivion.esm", 0x01351b);
        const auto sMuurine = ESM::FormKey::content("oblivion.esm", 0x013bc6);
        const auto sExecutionShock = ESM::FormKey::content("oblivion.esm", 0x08173b);
        const auto sColdFlameQuest = ESM::FormKey::content("oblivion.esm", 0x0120e9);
        const auto sAgnonFlameSpell = ESM::FormKey::content("oblivion.esm", 0x013209);
        const auto sAgnonFlameEffect = ESM::FormKey::content("oblivion.esm", 0x013208);
        const auto sAgnonFlameShader = ESM::FormKey::content("oblivion.esm", 0x0806e8);
        constexpr std::string_view sScriptEffectStart = "scripteffectstart";
        constexpr std::string_view sScriptEffectUpdate = "scripteffectupdate";
        constexpr std::string_view sScriptEffectFinish = "scripteffectfinish";
        const auto sObeliskQuest = ESM::FormKey::content("oblivion.esm", 0x062d30);
        const auto sObeliskScript = ESM::FormKey::content("oblivion.esm", 0x08d302);
        const auto sObeliskTurnOn = ESM::FormKey::content("oblivion.esm", 0x08d9db);
        constexpr std::string_view sObeliskOwnershipCleared = "obscript.obelisk_ownership_cleared";
        const auto sGatekeeperQuest = ESM::FormKey::content("oblivion.esm", 0x013564);
        const auto sGatekeeperCistern = ESM::FormKey::content("oblivion.esm", 0x07a8a0);

        // Formatting arguments precede the literal button labels. Consume the
        // placeholders before handing the remaining labels to the existing UI.
        class NativeMessageFormatter : public Misc::MessageFormatParser
        {
            const std::vector<ObScript::Value>& mArguments;
            std::size_t mNext = 1;
            std::string mText;

            template <class T>
            void append(const std::string& format, T value)
            {
                const int length = std::snprintf(nullptr, 0, format.c_str(), value);
                if (length < 0)
                    throw ObScript::RuntimeError("OBSV115", "invalid native message format", "MessageBox");
                std::string text(static_cast<std::size_t>(length) + 1, '\0');
                std::snprintf(text.data(), text.size(), format.c_str(), value);
                text.resize(length);
                mText += text;
            }

            void visitedCharacter(char c) override { mText += c; }

            void visitedPlaceholder(Placeholder placeholder, int flags, int width, int precision,
                Notation notation) override
            {
                if (mNext == mArguments.size())
                    throw ObScript::RuntimeError("OBSV115", "missing native message format argument", "MessageBox");
                const auto& value = mArguments[mNext++];
                std::string format = "%";
                if (flags & AlignLeft) format += '-';
                if (flags & PositiveSign) format += '+';
                if (flags & PositiveSpace) format += ' ';
                if (flags & AlternateForm) format += '#';
                if (flags & PrependZero) format += '0';
                if (width >= 0) format += std::to_string(width);
                if (precision >= 0) format += "." + std::to_string(precision);
                if (placeholder == StringPlaceholder)
                {
                    format += 's';
                    const auto text = ObScript::valueString(value);
                    append(format, text.c_str());
                }
                else if (placeholder == IntegerPlaceholder)
                {
                    format += "lld";
                    append(format, static_cast<long long>(ObScript::asInteger(value)));
                }
                else
                {
                    format += static_cast<char>(notation);
                    append(format, ObScript::asNumber(value));
                }
            }

        public:
            explicit NativeMessageFormatter(const std::vector<ObScript::Value>& arguments)
                : mArguments(arguments)
            {
            }

            const std::string& text() const { return mText; }

            std::vector<std::string> buttons() const
            {
                std::vector<std::string> result;
                for (auto i = mNext; i < mArguments.size(); ++i)
                {
                    const auto* label = std::get_if<std::string>(&mArguments[i]);
                    if (!label)
                        throw ObScript::RuntimeError("OBSV115", "native message button must be a string", "MessageBox");
                    result.push_back(*label);
                }
                return result;
            }
        };

        bool nativeInventoryOwner(const Ptr& actor)
        {
            if (actor.isEmpty())
                return false;
            if (actor.getType() == ESM::REC_CONT4)
                return actor.getRefData().getCustomData() != nullptr;
            if (actor.getType() == ESM::REC_NPC_4)
                return actor.get<ESM4::Npc>()->mBase && actor.get<ESM4::Npc>()->mBase->mIsTES4;
            if (actor.getType() == ESM::REC_CREA4)
                return actor.get<ESM4::Creature>()->mBase
                    && actor.get<ESM4::Creature>()->mBase->mAttackReach.has_value();
            return false;
        }

        std::string lower(std::string_view value)
        {
            return Misc::StringUtils::lowerCase(value);
        }

        std::string_view oblivionEventName(std::string_view event)
        {
            // The TES4 event table registers OnPackageEnd as an alias for OnPackageDone.
            return Misc::StringUtils::ciEqual(event, "onpackageend") ? "onpackagedone" : event;
        }

        std::string jsonEscape(std::string_view value)
        {
            std::ostringstream out;
            for (const unsigned char c : value)
            {
                switch (c)
                {
                    case '\\': out << "\\\\"; break;
                    case '"': out << "\\\""; break;
                    case '\n': out << "\\n"; break;
                    case '\r': out << "\\r"; break;
                    case '\t': out << "\\t"; break;
                    default:
                        if (c < 0x20)
                            out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << unsigned(c);
                        else
                            out << c;
                }
            }
            return out.str();
        }

        std::vector<std::string> words(std::string_view line)
        {
            std::vector<std::string> result;
            std::string current;
            char quote = 0;
            for (std::size_t i = 0; i < line.size(); ++i)
            {
                const char c = line[i];
                if (quote != 0)
                {
                    if (c == quote)
                        quote = 0;
                    else if (c == '\\' && i + 1 < line.size())
                        current.push_back(line[++i]);
                    else
                        current.push_back(c);
                }
                else if (c == '"' || c == '\'')
                    quote = c;
                else if (std::isspace(static_cast<unsigned char>(c)))
                {
                    if (!current.empty())
                    {
                        result.push_back(std::move(current));
                        current.clear();
                    }
                }
                else if (c == '#')
                    break;
                else
                    current.push_back(c);
            }
            if (!current.empty())
                result.push_back(std::move(current));
            return result;
        }

        ESM::FormId scriptId(const Ptr& ptr)
        {
            switch (ptr.getClass().getType())
            {
                case ESM::REC_ACTI4: return ptr.get<ESM4::Activator>()->mBase->mScriptId;
                case ESM::REC_ALCH4: return ptr.get<ESM4::Potion>()->mBase->mScriptId;
                case ESM::REC_APPA4: return ptr.get<ESM4::Apparatus>()->mBase->mScriptId;
                case ESM::REC_ARMO4: return ptr.get<ESM4::Armor>()->mBase->mScriptId;
                case ESM::REC_BOOK4: return ptr.get<ESM4::Book>()->mBase->mScriptId;
                case ESM::REC_CLOT4: return ptr.get<ESM4::Clothing>()->mBase->mScriptId;
                case ESM::REC_CONT4: return ptr.get<ESM4::Container>()->mBase->mScriptId;
                case ESM::REC_CREA4: return ptr.get<ESM4::Creature>()->mBase->mScriptId;
                case ESM::REC_DOOR4: return ptr.get<ESM4::Door>()->mBase->mScriptId;
                case ESM::REC_FLOR4: return ptr.get<ESM4::Flora>()->mBase->mScriptId;
                case ESM::REC_FURN4: return ptr.get<ESM4::Furniture>()->mBase->mScriptId;
                case ESM::REC_INGR4: return ptr.get<ESM4::Ingredient>()->mBase->mScriptId;
                case ESM::REC_KEYM4: return ptr.get<ESM4::Key>()->mBase->mScriptId;
                case ESM::REC_LIGH4: return ptr.get<ESM4::Light>()->mBase->mScriptId;
                case ESM::REC_MISC4: return ptr.get<ESM4::MiscItem>()->mBase->mScriptId;
                case ESM::REC_NPC_4: return ptr.get<ESM4::Npc>()->mBase->mScriptId;
                case ESM::REC_SGST4: return ptr.get<ESM4::SigilStone>()->mBase->mScriptId;
                case ESM::REC_SLGM4: return ptr.get<ESM4::SoulGem>()->mBase->mScriptId;
                case ESM::REC_WEAP4: return ptr.get<ESM4::Weapon>()->mBase->mScriptId;
                default: return {};
            }
        }

        std::int32_t boundedCount(const ObScript::Value& value)
        {
            return static_cast<std::int32_t>(std::clamp<std::int64_t>(ObScript::asInteger(value),
                std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
        }

        ESM4::RuntimeScriptValue saveValue(const ObScript::Value& value)
        {
            return std::visit(
                [](const auto& item) -> ESM4::RuntimeScriptValue {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, ObScript::ReferenceValue>)
                    {
                        if (!item.mKey.isNull())
                            return item.mKey;
                        if (!item.mName.empty())
                            return item.mName;
                        return std::monostate{};
                    }
                    else
                        return item;
                },
                value);
        }

        ObScript::Value loadValue(const ESM4::RuntimeScriptValue& value)
        {
            return std::visit(
                [](const auto& item) -> ObScript::Value {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, ESM::FormKey>)
                        return ObScript::ReferenceValue{ item, {} };
                    else
                        return item;
                },
                value);
        }

        std::optional<double> numericScriptValue(const ObScript::Value& value)
        {
            return std::visit(
                [](const auto& item) -> std::optional<double> {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, std::int64_t> || std::is_same_v<T, double>)
                        return static_cast<double>(item);
                    else
                        return std::nullopt;
                },
                value);
        }
    }

    OblivionScriptManager::OblivionScriptManager(
        World& world, ESMStore& store, const std::vector<std::string>& contentFiles)
        : mWorld(world)
        , mStore(store)
        , mResolver(contentFiles)
        , mCache(&mCoverage)
    {
        compileCorpus();
        indexNativeVoices();
        loadScheduledEvents();
    }

    void OblivionScriptManager::compileCorpus()
    {
        ObScript::Corpus corpus;
        const auto revision = [&](const ESM::FormKey& key) {
            const ESM::FormRecordMetadata* record = mStore.getFormKeyIndex().winner(key);
            return record == nullptr ? std::string{} : record->mWinningPlugin;
        };
        for (const ESM4::Script& script : mStore.get<ESM4::Script>())
            corpus.add(script, revision(script.mFormKey));
        for (const ESM4::Quest& quest : mStore.get<ESM4::Quest>())
        {
            corpus.add(quest, revision(quest.mFormKey));
            const ESM::FormKey script = mResolver.toFormKey(quest.mQuestScript);
            if (!script.isNull())
                mQuestScripts[quest.mFormKey] = script;
            ESM4::RuntimeQuestState state;
            state.mQuest = quest.mFormKey;
            state.mRunning = (quest.mData.flags & ESM4::Quest::Flag_StartGameEnabled) != 0;
            mQuests.emplace(state.mQuest, std::move(state));
        }
        for (const ESM4::DialogInfo& info : mStore.get<ESM4::DialogInfo>())
        {
            corpus.add(info, revision(info.mFormKey));
        }
        corpus.finalize();

        for (const ObScript::ScriptUnit& unit : corpus.units())
        {
            const ObScript::CompilationResult result = mCache.compile(unit);
            if (!result.mProgram)
            {
                ++mCompilationFailures;
                for (const auto& diagnostic : result.mDiagnostics)
                {
                    Log(Debug::Error) << "M7 ObScript compile: unit=" << unit.mId.serialize()
                                      << " code=" << diagnostic.mDiagnostic.mCode
                                      << " message=" << diagnostic.mDiagnostic.mMessage;
                    if (auto* observation = mWorld.getOblivionObservation())
                        observation->diagnostic(diagnostic.mDiagnostic.mMessage);
                }
                continue;
            }
            ++mCompiledUnits;
            mProgramsByUnit.emplace(unit.mId.serialize(), result.mProgram);
            switch (unit.mId.mContext)
            {
                case ObScript::ExecutionContext::Object:
                case ObScript::ExecutionContext::Quest:
                case ObScript::ExecutionContext::Effect:
                case ObScript::ExecutionContext::Global:
                    mScripts[unit.mId.mOwner] = result.mProgram;
                    break;
                case ObScript::ExecutionContext::DialogueResult:
                    mDialogueResults[unit.mId.mOwner].push_back(result.mProgram);
                    break;
                case ObScript::ExecutionContext::QuestResult:
                    mQuestResults[unit.mId.mOwner].push_back(result.mProgram);
                    break;
            }
        }
        const auto indexBaseScripts = [&](const auto& store) {
            for (const auto& base : store)
            {
                const ESM::FormKey script = mResolver.toFormKey(base.mScriptId);
                const auto program = mScripts.find(script);
                const auto baseKey = store.findFormKey(ESM::RefId(base.mId));
                if (program != mScripts.end() && baseKey)
                    mBaseScripts[*baseKey] = program->second;
            }
        };
        indexBaseScripts(mStore.get<ESM4::Activator>());
        indexBaseScripts(mStore.get<ESM4::Potion>());
        indexBaseScripts(mStore.get<ESM4::Apparatus>());
        indexBaseScripts(mStore.get<ESM4::Armor>());
        indexBaseScripts(mStore.get<ESM4::Book>());
        indexBaseScripts(mStore.get<ESM4::Clothing>());
        indexBaseScripts(mStore.get<ESM4::Container>());
        indexBaseScripts(mStore.get<ESM4::Creature>());
        indexBaseScripts(mStore.get<ESM4::Door>());
        indexBaseScripts(mStore.get<ESM4::Flora>());
        indexBaseScripts(mStore.get<ESM4::Furniture>());
        indexBaseScripts(mStore.get<ESM4::Ingredient>());
        indexBaseScripts(mStore.get<ESM4::Key>());
        indexBaseScripts(mStore.get<ESM4::Light>());
        indexBaseScripts(mStore.get<ESM4::MiscItem>());
        indexBaseScripts(mStore.get<ESM4::Npc>());
        indexBaseScripts(mStore.get<ESM4::SigilStone>());
        indexBaseScripts(mStore.get<ESM4::SoulGem>());
        indexBaseScripts(mStore.get<ESM4::Weapon>());
        const auto indexReferences = [&](const auto& store) {
            for (const auto& reference : store)
                if (!reference.mFormKey.isNull())
                    mReferenceBases[reference.mFormKey] = mResolver.toFormKey(reference.mBaseObj);
        };
        indexReferences(mStore.get<ESM4::Reference>());
        indexReferences(mStore.get<ESM4::ActorCharacter>());
        indexReferences(mStore.get<ESM4::ActorCreature>());
        Log(Debug::Info) << "M7 ObScript runtime: compiled=" << mCompiledUnits
                         << " failed=" << mCompilationFailures << " scripts=" << mScripts.size()
                         << " quest-results=" << mQuestResults.size()
                         << " dialogue-results=" << mDialogueResults.size();
    }

    void OblivionScriptManager::indexNativeVoices()
    {
        const VFS::Manager* vfs = MWBase::Environment::get().getResourceSystem()->getVFS();
        if (vfs == nullptr)
            return;
        for (const VFS::Path::Normalized& path
            : vfs->getRecursiveDirectoryIterator(VFS::Path::NormalizedView("sound/voice/")))
        {
            const std::string_view value = path.value();
            if (!value.ends_with(".mp3"))
                continue;
            constexpr std::string_view prefix = "sound/voice/";
            const std::size_t pluginEnd = value.find('/', prefix.size());
            if (pluginEnd == std::string_view::npos)
                continue;
            const std::size_t response = value.rfind('_', value.size() - 5);
            const std::size_t form = response == std::string_view::npos ? response : value.rfind('_', response - 1);
            if (form == std::string_view::npos || response - form != 9)
                continue;
            std::uint32_t localId = 0;
            const std::string_view token = value.substr(form + 1, 8);
            const auto parsed = std::from_chars(token.data(), token.data() + token.size(), localId, 16);
            if (parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size())
                mNativeVoiceFiles[ESM::FormKey::content(value.substr(prefix.size(), pluginEnd - prefix.size()), localId)]
                    .push_back(path.value());
        }
        for (auto& [_, paths] : mNativeVoiceFiles)
            std::sort(paths.begin(), paths.end());
        Log(Debug::Info) << "M10 native voice index: infos=" << mNativeVoiceFiles.size();
    }

    std::optional<ESM::FormKey> OblivionScriptManager::selectNativeDialogueInfo(
        const ESM::FormKey& topic, const Ptr& actor, const Ptr& target, std::optional<int> serviceMenu) const
    {
        requireMutableRuntime();
        // Original52F010 rejects a deleted topic before visiting its arrays.
        // Deleted definitions are absent from the live typed store.
        if (!mStore.search<ESM4::Dialogue>(topic))
            return std::nullopt;
        const bool diagnose = mDiagnosedVoiceTopics.emplace(topic, keyFor(actor)).second;
        const auto groups = mStore.getOblivionDialogueTopics().ordered(topic, [&](const ESM::FormKey& key) {
            const auto* quest = mStore.search<ESM4::Quest>(key);
            return quest ? int(quest->mData.priority) : -1;
        });
        std::vector<const ESM4::DialogInfo*> infos;
        std::vector<const ESM4::Quest*> quests;
        for (const auto& group : groups)
        {
            const auto* quest = mStore.search<ESM4::Quest>(group.mQuest);
            const auto state = mQuests.find(group.mQuest);
            if (!quest || state == mQuests.end() || !state->second.mRunning)
                continue;
            for (const auto& key : group.mInfos)
            {
                infos.push_back(mStore.search<ESM4::DialogInfo>(key));
                quests.push_back(quest);
            }
        }
        if (diagnose)
            Log(Debug::Info) << "Native dialogue lookup: topic=" << topic.serialize()
                << " actor=" << keyFor(actor).serialize()
                << " infos=" << infos.size();
        if (infos.empty())
            return std::nullopt;
        const auto* definition = ESM4::selectDialogueInfo(infos, [&](const ESM4::DialogInfo& info, std::size_t index) {
            const auto* ai = mWorld.getOblivionAiService();
            if (ai == nullptr)
                return false;
            if (!ESM4::dialogueInfoHistoryEligible(info, true, hasSpokenDialogueInfo(info.mFormKey)))
                return false;
            const auto sequence = ESM4::dialogueInfoConditions(*quests[index], info);
            const auto conditions = ai->evaluateDialogueConditions(actor, target, sequence, diagnose, nullptr, serviceMenu);
            if (diagnose)
                Log(Debug::Info) << "Native dialogue candidate: info=" << info.mFormKey.serialize()
                    << " result=" << static_cast<int>(conditions);
            if (conditions == ESM4::ConditionResult::Unsupported || conditions == ESM4::ConditionResult::MissingContext)
            {
                // A missing condition disqualifies this response. Other responses
                // and the ambient simulation must still get their turn.
                if (diagnose)
                    Log(Debug::Warning) << "Skipping native dialogue response with unresolved condition: "
                                        << info.mFormKey.serialize();
                return false;
            }
            return conditions == ESM4::ConditionResult::True;
        }, [&]() {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat)
                throw std::runtime_error("Native dialogue selection requires the native random authority");
            return combat->drawNativeRandom();
        });
        return definition ? std::optional(definition->mFormKey) : std::nullopt;
    }

    OblivionScriptManager::NativeVoice OblivionScriptManager::findNativeVoice(
        const ESM::FormKey& info, const Ptr& actor, const ESM::FormKey& voiceType, bool firstResponseOnly) const
    {
        const auto* definition = mStore.search<ESM4::DialogInfo>(info);
        const auto files = mNativeVoiceFiles.find(info);
        if (!definition || files == mNativeVoiceFiles.end())
            return NativeVoice{info, {}};
        std::string race;
        std::string sex;
        const ESM4::Npc* npc = nullptr;
        if (!voiceType.isNull())
            npc = mStore.search<ESM4::Npc>(voiceType);
        if (npc == nullptr && !actor.isEmpty() && actor.getClass().getType() == ESM::REC_NPC_4)
            npc = actor.get<ESM4::Npc>()->mBase;
        const bool player = npc == nullptr && !actor.isEmpty() && actor == mWorld.getPlayerPtr();
        if (npc != nullptr || player)
        {
            const auto* proxy = player ? actor.get<ESM::NPC>()->mBase : nullptr;
            const bool female = proxy ? !proxy->isMale() : (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0;
            const auto* playerRace = proxy ? proxy->mRace.getIf<ESM::FormId>() : nullptr;
            const auto resolveRace = [&](ESM::FormId id) { return mStore.get<ESM4::Race>().search(ESM::RefId(id)); };
            const auto* raceForm = proxy ? (playerRace ? resolveRace(*playerRace) : nullptr) : resolveRace(npc->mRace);
            const ESM4::Race* voiceRace = ESM4::dialogueVoiceRace(raceForm, female, resolveRace);
            if (voiceRace == nullptr)
                throw std::runtime_error("Native dialogue voice race is unresolved or cyclic");
            race = lower(voiceRace->mFullName);
            sex = female ? "f" : "m";
        }

        const auto selected = ESM4::dialogueVoiceFiles(*definition, files->second, race, sex, firstResponseOnly);
        Log(Debug::Info) << "Native dialogue voices: info=" << info.serialize()
            << " files=" << files->second.size() << " responses=" << definition->mResponses.size()
            << " matched=" << selected.has_value();
        return NativeVoice{info, selected.value_or(std::vector<std::string>{})};
    }

    std::vector<std::string> OblivionScriptManager::menuVoiceFiles(const ESM::FormKey& info, const Ptr& actor) const
    {
        try
        {
            return findNativeVoice(info, actor, {}).mFiles;
        }
        catch (const std::runtime_error& e)
        {
            Log(Debug::Warning) << "Native dialogue voice unavailable for " << info.serialize() << ": " << e.what();
            return {};
        }
    }

    std::optional<ESM::FormKey> OblivionScriptManager::nextConversationInfo(const ESM::FormKey& previous,
        Ptr& speaker, Ptr& listener) const
    {
        const auto* info = mStore.search<ESM4::DialogInfo>(previous);
        if (!info || (info->mInfoFlags & ESM4::INFO_Goodbye) || info->mNextSpeaker > 2)
            return std::nullopt;
        for (const auto& link : info->mChoiceTopics)
        {
            if (info->mNextSpeaker != 1)
                if (auto next = selectNativeDialogueInfo(link, listener, speaker))
                {
                    std::swap(speaker, listener);
                    return next;
                }
            if (info->mNextSpeaker != 0)
                if (auto next = selectNativeDialogueInfo(link, speaker, listener))
                    return next;
        }
        return std::nullopt;
    }

    bool OblivionScriptManager::playSelectedIdle(const Ptr& actor, std::optional<unsigned> packageUses)
    {
        auto* ai = mWorld.getOblivionAiService();
        if (actor.isEmpty() || !actor.getClass().isActor() || !ai || !mWorld.mRendering
            || !mWorld.mRendering->getAnimation(actor)) return false;
        const auto& store = mStore.get<ESM4::IdleAnimation>();
        if (!mIdleTree)
        {
            std::vector<const ESM4::IdleAnimation*> records;
            records.reserve(store.getSize());
            for (const auto& idle : store) records.push_back(&idle);
            mIdleTree = std::make_unique<ESM4::IdleTree>(ESM4::rootedIdleAnimations(records));
        }
        const std::string skeleton = actor.getClass().getCorrectedModel(actor);
        const auto player = mWorld.getPlayerPtr();
        const auto* selected = mIdleTree->select([&](const ESM4::IdleAnimation& idle) {
            return ai->evaluateDialogueConditions(actor, player, idle.mConditions) == ESM4::ConditionResult::True;
        }, [&](const ESM4::IdleAnimation& idle) {
            return MWMechanics::oblivionPickIdleAnimationGroup(idle, skeleton).has_value();
        });
        const auto group = selected ? MWMechanics::oblivionPickIdleAnimationGroup(*selected, skeleton) : std::nullopt;
        auto mechanics = MWBase::Environment::get().getMechanicsManager();
        bool played = false;
        if (group)
        {
            // Release the actor after the finite gesture, including KFs
            // without explicit loop keys.
            played = mechanics->playAnimationGroupLua(
                actor, *group, packageUses.value_or(1) - 1, 1.f, "start", "stop", true);
            if (!packageUses)
                persistAnimationState(keyFor(actor), *group, 0, played, true);
        }
        if (played)
            if (auto* state = referenceState(keyFor(actor)))
                state->mCustomState[SelectedIdleGroup] = *group;
        const auto id = selected ? store.findFormKey(ESM::RefId(selected->mId)) : std::nullopt;
        trace("pickidle actor=" + keyFor(actor).serialize() + " idle=" + (id ? id->serialize() : "null")
            + " group=" + group.value_or("") + " played=" + (played ? "true" : "false"));
        return played;
    }

    std::string_view OblivionScriptManager::selectedIdleAnimation(const Ptr& actor) const
    {
        if (const auto* state = referenceState(keyFor(actor)))
        {
            const auto idle = state->mCustomState.find(SelectedIdleGroup);
            if (idle != state->mCustomState.end())
                if (const auto* group = std::get_if<std::string>(&idle->second))
                    return *group;
        }
        return {};
    }

    void OblivionScriptManager::showSpeechSubtitle(const ESM::FormKey& info, std::size_t response, const Ptr& speaker)
    {
        if (!mShowDialogSubtitles || !Settings::gui().mSubtitles || speaker.isEmpty()
            || !speaker.isInCell() || !mWorld.getWorldScene().isCellActive(*speaker.getCell()))
            return;
        const auto* record = mStore.search<ESM4::DialogInfo>(info);
        if (record && response < record->mResponses.size() && !record->mResponses[response].mText.empty())
        {
            MWBase::Environment::get().getWindowManager()->messageBox(
                record->mResponses[response].mText, MWGui::ShowInDialogueMode_Never);
            trace("dialog-subtitle info=" + info.serialize() + " response=" + std::to_string(response));
        }
    }

    double OblivionScriptManager::playNativeVoiceFiles(const Ptr& speaker, const ESM::FormKey& info,
        const std::vector<std::string>& files, const Ptr& listener)
    {
        if (files.empty()) return 0;
        auto manager = MWBase::Environment::get().getSoundManager();
        NativeSpeech speech;
        speech.mInfo = info;
        if (!listener.isEmpty()) speech.mListener = keyFor(listener);
        double duration = 0;
        for (const auto& file : files)
        {
            const double seconds = manager->getSoundFileDuration(VFS::Path::Normalized(file));
            if (!std::isfinite(seconds) || seconds <= 0)
                throw std::runtime_error("Native dialogue response has no valid duration: " + file);
            speech.mResponses.emplace_back(file, seconds);
            duration += seconds;
        }
        speech.mRemaining = speech.mResponses.front().second;
        const VFS::Path::Normalized path(files.front());
        if (!speaker.isEmpty() && (speaker.getType() == ESM::REC_NPC_4 || speaker.getType() == ESM::REC_CREA4))
            manager->say(speaker, path);
        else
            manager->say(path);
        showSpeechSubtitle(info, 0, speaker);
        mNativeSpeech.insert_or_assign(keyFor(speaker), std::move(speech));
        return duration;
    }

    std::string OblivionScriptManager::Conversation::encode() const
    {
        std::ostringstream out;
        out << std::quoted(mPartner.serialize());
        for (const auto& [info, partner] : mTurns)
            out << ' ' << std::quoted(info.serialize()) << ' ' << partner;
        return out.str();
    }

    OblivionScriptManager::Conversation OblivionScriptManager::Conversation::decode(const std::string& data)
    {
        std::istringstream in(data);
        Conversation result;
        std::string key;
        in >> std::quoted(key);
        result.mPartner = ESM::FormKey::deserialize(key);
        while (in >> std::ws && !in.eof())
        {
            bool partner;
            if (!(in >> std::quoted(key) >> partner) || result.mTurns.size() >= 64)
                throw std::runtime_error("Invalid saved NPC conversation");
            result.mTurns.emplace_back(ESM::FormKey::deserialize(key), partner);
        }
        if (result.mTurns.empty() || result.mPartner.isNull())
            throw std::runtime_error("Missing participants or turns in saved NPC conversation");
        return result;
    }

    std::int64_t OblivionScriptManager::advanceConversation(const ESM::FormKey& owner, Conversation conversation,
        std::optional<ESM::FormKey> next)
    {
        Ptr speaker = ptrFor(owner), listener = ptrFor(conversation.mPartner);
        const auto available = [](const Ptr& actor) {
            return !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4 && actor.getRefData().isEnabled()
                && actor.getCellRef().getCount() > 0 && !actor.getClass().getCreatureStats(actor).isDead();
        };
        if (!available(speaker) || !available(listener)) return 0;
        if (!conversation.mTurns.empty())
        {
            const auto& [previous, partner] = conversation.mTurns.back();
            if (partner) std::swap(speaker, listener);
            dispatchDialogueResponseResult(previous, speaker);
            next = nextConversationInfo(previous, speaker, listener);
        }
        while (next && conversation.mTurns.size() < 64 && available(speaker) && available(listener))
        {
            const auto* info = mStore.search<ESM4::DialogInfo>(*next);
            const std::pair turn{*next, keyFor(speaker) == conversation.mPartner};
            if (!info || info->mDialType != 1 || std::ranges::find(conversation.mTurns, turn) != conversation.mTurns.end())
                break;
            conversation.mTurns.push_back(turn);
            trace("conversation-response info=" + next->serialize() + " ref=" + keyFor(speaker).serialize()
                + " target=" + keyFor(listener).serialize());
            dispatchImmediateDialogueResult(*next, speaker);
            if (playNativeVoiceFiles(speaker, *next, menuVoiceFiles(*next, speaker), listener) > 0)
            {
                // Audio is transient. Persist the current turn so reloading can
                // finish its result and select the next link without repeating it.
                if (auto* row = referenceState(owner))
                    row->mCustomState["obscript.conversation"] = conversation.encode();
                mConversations.insert_or_assign(owner, conversation);
                break;
            }
            dispatchDialogueResponseResult(*next, speaker);
            next = nextConversationInfo(*next, speaker, listener);
        }
        return static_cast<std::int64_t>(conversation.mTurns.size());
    }

    void OblivionScriptManager::updateConversations()
    {
        std::vector<ESM::FormKey> ready;
        for (const auto& [owner, conversation] : mConversations)
            if (!mNativeSpeech.contains(conversation.mTurns.back().second ? conversation.mPartner : owner))
                ready.push_back(owner);
        for (const auto& owner : ready)
        {
            auto entry = mConversations.extract(owner);
            if (entry.empty()) continue;
            if (auto* row = referenceState(owner))
                row->mCustomState.erase("obscript.conversation");
            advanceConversation(owner, std::move(entry.mapped()), std::nullopt);
        }
    }

    void OblivionScriptManager::dispatchImmediateDialogueResult(const ESM::FormKey& info, const Ptr& speaker)
    {
        const auto* record = mStore.search<ESM4::DialogInfo>(info);
        if (!record || !(record->mInfoFlags & ESM4::INFO_RunImmediately))
            return;
        if (mWorld.getScriptsEnabled())
            dispatchDialogueResult(info, 0, speaker);
        if (ESM4::dialogueResultMarksSpoken(record->mInfoFlags))
            markSpokenDialogueInfo(info);
    }

    double OblivionScriptManager::playPackageDialogue(const ESM::FormKey& info, const Ptr& speaker, const Ptr& listener)
    {
        dispatchImmediateDialogueResult(info, speaker);
        const auto files = menuVoiceFiles(info, speaker);
        const double seconds = playNativeVoiceFiles(speaker, info, files, listener);
        trace("package-conversation info=" + info.serialize() + " ref=" + keyFor(speaker).serialize()
            + " voice=" + (files.empty() ? std::string("missing") : files.front()) + " duration=" + std::to_string(seconds));
        dispatchDialogueResponseResult(info, speaker);
        return seconds;
    }

    void OblivionScriptManager::dispatchAutomaticDialogueResponse(
        const ESM::FormKey& topic, const Ptr& actor, const Ptr& target)
    {
        requireMutableRuntime();
        if (actor.isEmpty() || !mStore.search<ESM4::Dialogue>(topic)) return;
        MWBase::SoundManager* manager = MWBase::Environment::get().getSoundManager();
        const auto actorKey = keyFor(actor);
        const bool actorVoice = actor.getType() == ESM::REC_NPC_4 || actor.getType() == ESM::REC_CREA4;
        // Actual6334D0 clears the current voice handle before INFO selection;
        // it does not delete the independent ScriptSay response object.
        manager->stopSay(actorVoice ? actor : Ptr{});
        const auto selected = selectNativeDialogueInfo(topic, actor, target);
        if (!selected) return;
        const auto* definition = mStore.search<ESM4::DialogInfo>(*selected);
        if (!definition || definition->mResponses.empty()) return;
        const auto voice = findNativeVoice(*selected, actor, {}, true);
        if (!voice.mFiles.empty())
        {
            const VFS::Path::Normalized path(voice.mFiles.front());
            showSpeechSubtitle(*selected, 0, actor);
            if (actorVoice) manager->say(actor, path);
            else manager->say(path);
        }
        // Original6167B7 attempts playback, ignores its float return and then
        // invokes6B7C30. No automatic response queue survives that helper.
        dispatchDialogueResponseResult(*selected, actor);
        trace("automatic-speech topic=" + topic.serialize() + " info=" + selected->serialize()
            + " ref=" + actorKey.serialize() + " responses=1 voice="
            + (voice.mFiles.empty() ? std::string("missing") : voice.mFiles.front()));
    }

    void OblivionScriptManager::loadScheduledEvents()
    {
        if (const char* report = std::getenv("OPENMW_OBSCRIPT_REPORT"))
            mReportPath = report;
        if (const char* report = std::getenv("OPENMW_OBLIVION_SHADER_REPORT"))
            mShaderReportPath = report;
        const char* path = std::getenv("OPENMW_OBSCRIPT_EVENTS");
        if (path == nullptr || *path == '\0')
            return;
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("Cannot open OPENMW_OBSCRIPT_EVENTS file " + std::string(path));
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(input, line))
        {
            ++lineNumber;
            std::vector<std::string> tokens = words(line);
            if (tokens.empty())
                continue;
            ScheduledEvent event;
            if (lower(tokens.front()) == "at")
            {
                if (tokens.size() < 3)
                    throw std::runtime_error("Invalid M7 event line " + std::to_string(lineNumber));
                event.mAt = std::stod(tokens[1]);
                tokens.erase(tokens.begin(), tokens.begin() + 2);
            }
            event.mWords = std::move(tokens);
            mScheduledEvents.push_back(std::move(event));
        }
        std::stable_sort(mScheduledEvents.begin(), mScheduledEvents.end(),
            [](const ScheduledEvent& left, const ScheduledEvent& right) { return left.mAt < right.mAt; });
        Log(Debug::Info) << "M7 ObScript acceptance events: count=" << mScheduledEvents.size();
    }

    struct OblivionScriptManager::RetainedRuntime::Data
    {
        OblivionScriptManager* mOwner;
        decltype(OblivionScriptManager::mNativeSpeech) mNativeSpeech{};
        decltype(OblivionScriptManager::mConversations) mConversations{};
        ESM::FormKey mMessageBoxOwner;
        decltype(OblivionScriptManager::mDiagnosedVoiceTopics) mDiagnosedVoiceTopics{};
        decltype(OblivionScriptManager::mInstances) mInstances{};
        decltype(OblivionScriptManager::mQuests) mQuests{};
        decltype(OblivionScriptManager::mSpokenDialogueInfos) mSpokenDialogueInfos{};
        decltype(OblivionScriptManager::mDiagnostics) mDiagnostics{};
        decltype(OblivionScriptManager::mTrace) mTrace{};
        decltype(OblivionScriptManager::mSequence) mSequence{};
        decltype(OblivionScriptManager::mDepth) mDepth{};
        std::uint64_t mObjectUpdate = 0;
        decltype(OblivionScriptManager::mElapsed) mElapsed{};
        decltype(OblivionScriptManager::mSuppressedActivations) mSuppressedActivations{};
        decltype(OblivionScriptManager::mPlayerModelVisuals) mPlayerModelVisuals{};
        decltype(OblivionScriptManager::mEffectVisualOwners) mEffectVisualOwners{};
        bool mEffectVisualSceneReset = false;
        bool mShowDialogSubtitles = false;
        bool mDetached = false;
        bool mRetainedSelected = false;
        std::uint64_t mExpectedSequence;
        double mExpectedElapsed;
        explicit Data(OblivionScriptManager& owner)
            : mOwner(&owner)
            , mQuests(owner.mQuests)
            , mExpectedSequence(owner.mSequence)
            , mExpectedElapsed(owner.mElapsed)
        {
            // Acceptance-driver events and command telemetry remain process-local,
            // outside gameplay retention. Their executed flags must not roll back.
            for (auto& [_, quest] : mQuests)
            {
                quest.mStage = 0;
                quest.mCompletedStages.clear();
                quest.mJournal.clear();
                quest.mCompleted = false;
                if (const auto* record = owner.mStore.search<ESM4::Quest>(quest.mQuest))
                    quest.mRunning = (record->mData.flags & ESM4::Quest::Flag_StartGameEnabled) != 0;
            }
        }
        void swap(OblivionScriptManager& owner) noexcept
        {
            owner.mItemTransferIdentity.reset();
            using std::swap;
            swap(mShowDialogSubtitles, owner.mShowDialogSubtitles);
            swap(mNativeSpeech, owner.mNativeSpeech);
            swap(mConversations, owner.mConversations);
            swap(mMessageBoxOwner, owner.mMessageBoxOwner);
            swap(mDiagnosedVoiceTopics, owner.mDiagnosedVoiceTopics);
            swap(mInstances, owner.mInstances);
            swap(mQuests, owner.mQuests);
            swap(mSpokenDialogueInfos, owner.mSpokenDialogueInfos);
            swap(mDiagnostics, owner.mDiagnostics);
            swap(mTrace, owner.mTrace);
            swap(mSequence, owner.mSequence);
            swap(mDepth, owner.mDepth);
            swap(mObjectUpdate, owner.mObjectUpdate);
            swap(mElapsed, owner.mElapsed);
            swap(mSuppressedActivations, owner.mSuppressedActivations);
            swap(mPlayerModelVisuals, owner.mPlayerModelVisuals);
            swap(mEffectVisualOwners, owner.mEffectVisualOwners);
            swap(mEffectVisualSceneReset, owner.mEffectVisualSceneReset);
        }
    };
    OblivionScriptManager::~OblivionScriptManager()
    {
        if (mRetainedRuntime)
            mRetainedRuntime->mOwner = nullptr;
    }

    void OblivionScriptManager::requireMutableRuntime() const
    {
        if (mRetainedRuntime && !mRetainedRuntime->mDetached)
            throw std::logic_error("Native script runtime is retained but not detached");
    }

    OblivionScriptManager::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data)
        : mData(std::move(data))
    {
    }

    OblivionScriptManager::RetainedRuntime::~RetainedRuntime() { restore(); }
    OblivionScriptManager::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;

    OblivionScriptManager::RetainedRuntime&
    OblivionScriptManager::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            restore();
            mData = std::move(other.mData);
        }
        return *this;
    }

    OblivionScriptManager::RetainedRuntime OblivionScriptManager::retainRuntime()
    {
        if (mRetainedRuntime)
            throw std::logic_error("Native script runtime is already retained");
        // Retaining an active VM frame cannot isolate its host side effects.
        if (mDepth != 0)
            throw std::logic_error("Native script dispatch is active");
        auto data = std::make_unique<RetainedRuntime::Data>(*this);
        mRetainedRuntime = data.get();
        return RetainedRuntime(std::move(data));
    }

    bool OblivionScriptManager::RetainedRuntime::detach() noexcept
    {
        if (!mData || !mData->mOwner || mData->mDetached)
            return false;
        auto& owner = *mData->mOwner;
        if (owner.mSequence != mData->mExpectedSequence || owner.mElapsed != mData->mExpectedElapsed
            || owner.mDepth != 0)
            return false;
        mData->swap(owner);
        mData->mDetached = true;
        return true;
    }

    bool OblivionScriptManager::RetainedRuntime::exchange() noexcept
    {
        if (!mData || !mData->mOwner || !mData->mDetached || mData->mOwner->mDepth != 0)
            return false;
        mData->swap(*mData->mOwner);
        mData->mRetainedSelected = !mData->mRetainedSelected;
        return true;
    }

    bool OblivionScriptManager::RetainedRuntime::restore() noexcept
    {
        if (!mData || !mData->mOwner)
            return false;
        if (mData->mDetached && !mData->mRetainedSelected)
            mData->swap(*mData->mOwner);
        mData->mOwner->mRetainedRuntime = nullptr;
        mData.reset();
        return true;
    }

    void OblivionScriptManager::RetainedRuntime::discard() noexcept
    {
        if (!mData || !mData->mOwner)
            return;
        if (!mData->mDetached)
        {
            restore();
            return;
        }
        if (mData->mRetainedSelected)
            mData->swap(*mData->mOwner);
        mData->mOwner->mRetainedRuntime = nullptr;
        mData.reset();
    }

    void OblivionScriptManager::clear()
    {
        requireMutableRuntime();
        mItemTransferIdentity.reset();
        mShowDialogSubtitles = false;
        mNativeSpeech.clear();
        mConversations.clear();
        mPendingPlayerGreeting = {};
        mPlayerModelVisuals.clear();
        mEffectVisualOwners.clear();
        mEffectVisualSceneReset = true;
        mMessageBoxOwner = {};
        mDiagnosedVoiceTopics.clear();
        mInstances.clear();
        mSpokenDialogueInfos.clear();
        for (auto& [_, quest] : mQuests)
        {
            quest.mStage = 0;
            quest.mCompletedStages.clear();
            quest.mJournal.clear();
            quest.mCompleted = false;
            if (const ESM4::Quest* record = mStore.search<ESM4::Quest>(quest.mQuest))
                quest.mRunning = (record->mData.flags & ESM4::Quest::Flag_StartGameEnabled) != 0;
        }
        mDiagnostics.clear();
        mTrace.clear();
        mSequence = 0;
        mDepth = 0;
        mElapsed = 0;
        // OPENMW_OBSCRIPT_EVENTS is a process-local acceptance driver, not game content. Its commands must execute
        // once per launched scenario: replaying them after an in-process quickload can mutate actor values twice and
        // hide persistence regressions. A fresh process constructs a fresh manager with every event unexecuted.
    }

    void OblivionScriptManager::startNewGame()
    {
        requireMutableRuntime();
        clear();
        // CharacterGen is a native engine bootstrap quest rather than a
        // Start Game Enabled record. Starting it here lets its ordinary
        // GameMode script drive the tutorial state and package conditions.
        if (const auto characterGen = mStore.findEsm4FormKey("Charactergen"))
        {
            questState(*characterGen).mRunning = true;
            trace("startquest quest=" + characterGen->serialize() + " reason=new-game");
        }
    }

    ESM::FormKey OblivionScriptManager::keyFor(const Ptr& ptr) const
    {
        if (ptr.isEmpty())
            return {};
        if (ptr == mWorld.getPlayerConstPtr())
            return ESM::FormKey::dynamic("player", 1);
        const auto key = ptr.getCellRef().getFormKey();
        return key.isNull() ? ptr.getCellRef().getNativeScriptOwner() : key;
    }

    Ptr OblivionScriptManager::ptrFor(const ESM::FormKey& key)
    {
        if (ESM4::runtimeReferenceKey(key) == ESM::FormKey::dynamic("player", 1))
            return mWorld.getPlayerPtr();
        if (key.isDynamic() && key.mNamespace == "inventory-script")
        {
            auto& inventory = mWorld.getPlayerPtr().getClass().getInventoryStore(mWorld.getPlayerPtr());
            for (auto item = inventory.begin(); item != inventory.end(); ++item)
                if (item->getCellRef().getNativeScriptOwner() == key) return *item;
            return {};
        }
        if (const MWMechanics::OblivionAiService* oblivionAi = mWorld.getOblivionAiService())
            if (Ptr ptr = oblivionAi->resolveReference(key); !ptr.isEmpty())
                return ptr;
        const std::optional<ESM::FormId> id = mResolver.toFormId(key);
        if (!id)
            return {};
        Ptr ptr = mWorld.mWorldModel.getPtr(*id);
        if (!ptr.isEmpty())
            return ptr;
        const ESM::FormRecordMetadata* metadata = mStore.getFormKeyIndex().resolve(key);
        if (metadata != nullptr && metadata->mParent)
            if (const std::optional<ESM::FormId> cell = mResolver.toFormId(*metadata->mParent))
                static_cast<void>(mWorld.mWorldModel.getCell(ESM::RefId(*cell)));
        return mWorld.mWorldModel.getPtr(*id);
    }

    std::shared_ptr<const ObScript::Program> OblivionScriptManager::scriptFor(const Ptr& ptr) const
    {
        if (ptr.isEmpty())
            return {};
        const auto override = mWorld.getOblivionReferenceScriptOverride(ptr.getCellRef().getFormKey());
        const ESM::FormKey script = override.value_or(mResolver.toFormKey(scriptId(ptr)));
        if (override && override->isNull()) return {};
        const auto found = mScripts.find(script);
        if (found != mScripts.end()) return found->second;
        if (override) return {};
        const auto native = OblivionProfileServices::nativeItemId(mStore, ptr.getCellRef().getRefId());
        if (const auto* id = native.getIf<ESM::FormId>())
            if (const auto base = mBaseScripts.find(mResolver.toFormKey(*id)); base != mBaseScripts.end())
                return base->second;
        return {};
    }

    std::shared_ptr<const ObScript::Program> OblivionScriptManager::scriptFor(const ESM::FormKey& key)
    {
        if (const auto override = mWorld.getOblivionReferenceScriptOverride(key))
        {
            const auto program = mScripts.find(*override);
            return program == mScripts.end() ? nullptr : program->second;
        }
        if (const auto direct = mBaseScripts.find(key); direct != mBaseScripts.end())
            return direct->second;
        if (const Ptr ptr = ptrFor(key); !ptr.isEmpty())
            if (const auto program = scriptFor(ptr))
                return program;
        if (const auto reference = mReferenceBases.find(key); reference != mReferenceBases.end())
            if (const auto base = mBaseScripts.find(reference->second); base != mBaseScripts.end())
                return base->second;
        // Looking for a script must not create a saved row for an unscripted reference.
        if (const ESM4::RuntimeReferenceState* state = std::as_const(*this).referenceState(key))
            if (const auto base = mBaseScripts.find(state->mBase); base != mBaseScripts.end())
                return base->second;
        return {};
    }

    const ESM4::RuntimeQuestState* OblivionScriptManager::findQuestState(const ESM::FormKey& quest) const
    {
        const auto found = mQuests.find(quest);
        return found == mQuests.end() ? nullptr : &found->second;
    }

    std::vector<OblivionScriptManager::QuestStageSource> OblivionScriptManager::findQuestStageSources(
        const ESM::FormKey& quest) const
    {
        std::vector<QuestStageSource> result;
        for (const auto& [unit, program] : mProgramsByUnit)
            for (const auto& entry : program->mEntryPoints)
                for (std::size_t i = 2; i < entry.mCode.size(); ++i)
                {
                    const auto& call = entry.mCode[i];
                    if (call.mOpcode != ObScript::OpCode::Call || call.mText != "setstage"
                        || call.mArgumentCount != (call.mMemberCall ? 1u : 2u))
                        continue;
                    const auto& target = entry.mCode[i - 2];
                    if (target.mOpcode != ObScript::OpCode::LoadReference
                        || mStore.findEsm4FormKey(target.mText) != quest)
                        continue;
                    const auto& argument = entry.mCode[i - 1];
                    if (argument.mOpcode != ObScript::OpCode::PushInteger
                        && argument.mOpcode != ObScript::OpCode::LoadLocal)
                        continue;
                    const auto stage = argument.mOpcode == ObScript::OpCode::PushInteger
                        ? std::optional<int>(boundedCount(argument.mInteger))
                        : std::nullopt;
                    auto& source = result.emplace_back(
                        QuestStageSource{ program->mUnit, entry.mEvent, call.mLocation.mLine, stage, {} });
                    for (std::size_t j = 0; j < i; ++j)
                    {
                        const auto& guard = entry.mCode[j];
                        if (guard.mOpcode == ObScript::OpCode::JumpIfFalse && i < guard.mIndex)
                            source.mGuardLines.push_back(guard.mLocation.mLine);
                    }
                }
        return result;
    }

    std::optional<double> OblivionScriptManager::scriptVariable(
        const ESM::FormKey& target, std::int32_t index) const
    {
        if (index < 0)
            return std::nullopt;

        std::shared_ptr<const ObScript::Program> program;
        if (const auto override = mWorld.getOblivionReferenceScriptOverride(target))
        {
            if (const auto found = mScripts.find(*override); found != mScripts.end()) program = found->second;
        }
        else if (const auto direct = mBaseScripts.find(target); direct != mBaseScripts.end())
            program = direct->second;
        else if (const auto script = mScripts.find(target); script != mScripts.end())
            program = script->second;
        else if (const auto currentBase = mWorld.getOblivionReferenceBaseKey(target))
        {
            // Resident/dynamic references can be created after initial script
            // binding. Read their current base without materializing a cell or
            // constructing a second reference/script ownership cache.
            if (const auto base = mBaseScripts.find(*currentBase); base != mBaseScripts.end())
                program = base->second;
        }
        else if (const auto reference = mReferenceBases.find(target); reference != mReferenceBases.end())
        {
            if (const auto base = mBaseScripts.find(reference->second); base != mBaseScripts.end())
                program = base->second;
        }
        else if (const ESM4::RuntimeReferenceState* state = referenceState(target))
        {
            if (const auto base = mBaseScripts.find(state->mBase); base != mBaseScripts.end())
                program = base->second;
        }
        if (!program)
            return std::nullopt;
        return nativeScriptVariable(*program, target, index);
    }

    std::optional<double> OblivionScriptManager::questVariable(
        const ESM::FormKey& quest, std::int32_t index) const
    {
        if (index < 0)
            return std::nullopt;
        const auto script = mQuestScripts.find(quest);
        if (script == mQuestScripts.end())
            return std::nullopt;
        const auto program = mScripts.find(script->second);
        if (program == mScripts.end())
            return std::nullopt;
        return nativeScriptVariable(*program->second, quest, index);
    }

    std::optional<double> OblivionScriptManager::nativeScriptVariable(
        const ObScript::Program& program, const ESM::FormKey& context, std::int32_t index) const
    {
        const ESM4::Script* definition = mStore.search<ESM4::Script>(program.mUnit.mOwner);
        if (definition == nullptr)
            return std::nullopt;
        const auto local = ObScript::nativeLocalIndex(definition->mScript, program, index);
        if (!local)
            return std::nullopt;
        const InstanceKey key{ program.mUnit.serialize(), context };
        const auto instance = mInstances.find(key);
        if (instance == mInstances.end())
            return 0.0;
        if (*local >= instance->second.mLocals.size())
            return std::nullopt;
        return numericScriptValue(instance->second.mLocals[*local]);
    }

    std::optional<double> OblivionScriptManager::scriptVariable(const Ptr& target, std::string_view name) const
    {
        const auto program = scriptFor(target);
        if (!program) return std::nullopt;
        const auto instance = mInstances.find({program->mUnit.serialize(), keyFor(target)});
        for (std::size_t i = 0; i < program->mLocals.size(); ++i)
            if (Misc::StringUtils::ciEqual(program->mLocals[i].mName, name))
            {
                if (instance == mInstances.end()) return 0.0;
                if (i >= instance->second.mLocals.size()) return std::nullopt;
                return numericScriptValue(instance->second.mLocals[i]);
            }
        return std::nullopt;
    }

    std::optional<Ptr> OblivionScriptManager::scriptedLookTarget(const Ptr& actor) const
    {
        const auto actorKey = keyFor(actor);
        ESM::FormKey key;
        if (const auto speech = mNativeSpeech.find(actorKey); speech != mNativeSpeech.end())
            key = speech->second.mListener;
        if (key.isNull())
        {
            const auto* state = referenceState(actorKey);
            if (!state) return std::nullopt;
            const auto found = state->mCustomState.find("obscript.look_target");
            if (found == state->mCustomState.end()) return std::nullopt;
            const auto* saved = std::get_if<std::string>(&found->second);
            if (!saved) return Ptr{};
            key = ESM::FormKey::deserialize(*saved);
        }
        Ptr target;
        if (key == ESM::FormKey::dynamic("player", 1))
            target = mWorld.getPlayerPtr();
        else if (const auto id = mResolver.toFormId(key))
            target = mWorld.mWorldModel.getPtr(*id);
        // Looking never loads a remote cell or resurrects a disabled target.
        if (target.isEmpty() || !target.getRefData().isEnabled() || target.mRef->isDeleted()
            || !target.isInCell() || !actor.isInCell()
            || !mWorld.mWorldScene->getActiveCells().contains(target.getCell())
            || (target.getCell() != actor.getCell()
                && (!target.getCell()->isExterior() || !actor.getCell()->isExterior())))
            return Ptr{};
        return target;
    }

    OblivionScriptManager::Instance& OblivionScriptManager::instanceFor(
        const ObScript::Program& program, const ESM::FormKey& context)
    {
        requireMutableRuntime();
        Instance& instance = mInstances[{ program.mUnit.serialize(), context }];
        if (instance.mLocals.empty() && !program.mLocals.empty())
            instance.mLocals = ObScript::VirtualMachine::makeLocals(program);
        if (instance.mLocals.size() != program.mLocals.size())
            throw std::runtime_error("M7 persisted local layout does not match Program " + program.mUnit.serialize());
        return instance;
    }

    bool OblivionScriptManager::execute(const std::shared_ptr<const ObScript::Program>& program,
        const ESM::FormKey& instanceKey, const ESM::FormKey& self, std::string_view event,
        const ESM::FormKey& actionReference, const ESM::FormKey& filter,
        std::vector<ObScript::Value>* transientLocals)
    {
        requireMutableRuntime();
        if (!program)
            return false;
        const std::string requested = lower(oblivionEventName(event));
        if (mDepth >= 64)
        {
            ObScript::RuntimeDiagnostic diagnostic;
            diagnostic.mCode = "OBSV103";
            diagnostic.mMessage = "ObScript reentrancy limit exceeded";
            diagnostic.mUnit = program->mUnit;
            diagnostic.mEvent = requested;
            diagnostic.mSequence = ++mSequence;
            recordDiagnostic(diagnostic);
            return false;
        }
        const auto matchesEvent = [&](const ObScript::EntryPoint& entry) {
            return Misc::StringUtils::ciEqual(oblivionEventName(entry.mEvent), requested)
                || (entry.mEvent == "__stray" && requested == "__result");
        };
        const bool hasEntry = std::any_of(program->mEntryPoints.begin(), program->mEntryPoints.end(), matchesEvent);
        if (!hasEntry)
            return false;
        auto& locals = transientLocals ? *transientLocals : instanceFor(*program, instanceKey).mLocals;
        bool handled = false;
        ++mDepth;
        for (const ObScript::EntryPoint& entry : program->mEntryPoints)
        {
            if (!matchesEvent(entry))
                continue;
            bool matches = true;
            if (!entry.mRuntimeArguments.empty())
            {
                auto expected = ObScript::builtinReferenceKey(entry.mRuntimeArguments.front(), self, actionReference);
                if (!expected)
                    expected = mStore.findEsm4FormKey(entry.mRuntimeArguments.front());
                matches = expected && !expected->isNull() && *expected == (filter.isNull() ? actionReference : filter);
            }
            if (!matches)
                continue;
            handled = true;
            ObScript::RuntimeContext context;
            context.mUnit = program->mUnit;
            context.mInstance = instanceKey;
            context.mSelf = self;
            context.mActionReference = actionReference;
            context.mEvent = requested;
            context.mSecondsPassed = mWorld.mScriptsEnabled ? mWorld.mLastOblivionScriptSeconds : 0;
            context.mSequence = ++mSequence;
            context.mDepth = mDepth;
            if (requested != "gamemode" && requested != "menumode" && requested != "scripteffectupdate")
                trace("dispatch sequence=" + std::to_string(context.mSequence) + " depth="
                    + std::to_string(context.mDepth) + " event=" + requested
                    + " unit=" + program->mUnit.serialize() + " instance=" + instanceKey.serialize());
            const ObScript::ExecutionReport report = mVm.execute(*program, entry, locals, *this, context);
            for (const ObScript::RuntimeDiagnostic& diagnostic : report.mDiagnostics)
                recordDiagnostic(diagnostic);
            if (report.mReturned)
                break;
        }
        --mDepth;
        if (!mDepth && !mDiscardedItemScripts.empty())
        {
            for (const auto& owner : mDiscardedItemScripts)
                retireConsumedInventoryOwner(owner);
            mDiscardedItemScripts.clear();
        }
        if (!mDepth && !mPendingPlayerGreeting.isNull())
        {
            const auto speaker = std::exchange(mPendingPlayerGreeting, ESM::FormKey{});
            openPlayerGreeting(ptrFor(speaker));
        }
        return handled;
    }

    bool OblivionScriptManager::openPlayerGreeting(const Ptr& speaker)
    {
        const auto player = mWorld.getPlayerPtr();
        const auto windows = MWBase::Environment::get().getWindowManager();
        if (speaker.isEmpty() || speaker.getType() != ESM::REC_NPC_4
            || !speaker.getRefData().isEnabled() || speaker.getCellRef().getCount() <= 0
            || speaker.getClass().getCreatureStats(speaker).isDead() || player.isEmpty()
            || player.getClass().getCreatureStats(player).isDead() || windows->containsMode(MWGui::GM_Dialogue))
            return false;
        windows->pushGuiMode(MWGui::GM_Dialogue, speaker);
        trace("conversation-player ref=" + keyFor(speaker).serialize());
        return true;
    }

    std::shared_ptr<const ObScript::Program> OblivionScriptManager::levelledPlacementScript(const ESM::FormKey& key) const
    {
        const ESM4::LevelledCreature* list = nullptr;
        if (key.isContent())
        {
            if (const auto* placed = mStore.get<ESM4::Reference>().search(key))
                list = mStore.get<ESM4::LevelledCreature>().search(placed->mBaseObj);
        }
        else if (key.isDynamic() && key.mNamespace == "native-reference")
        {
            if (const auto* saved = referenceState(key))
                if (const auto it = saved->mCustomState.find("native.spawn.requested_base"); it != saved->mCustomState.end())
                    list = mStore.get<ESM4::LevelledCreature>().search(ESM::FormKey::deserialize(std::get<std::string>(it->second)));
        }
        if (!list || list->mScriptId.isZeroOrUnset()) return {};
        const auto it = mScripts.find(mResolver.toFormKey(list->mScriptId));
        return it != mScripts.end() ? it->second : nullptr;
    }

    bool OblivionScriptManager::dispatchObjectEvent(
        const Ptr& self, std::string_view event, const Ptr& actionReference)
    {
        requireMutableRuntime();
        return dispatchObjectEvent(keyFor(self), event, keyFor(actionReference));
    }

    bool OblivionScriptManager::dispatchObjectEvent(
        const ESM::FormKey& self, std::string_view event, const ESM::FormKey& actionReference, const ESM::FormKey& filter)
    {
        requireMutableRuntime();
        const auto dispatch = [&](const std::shared_ptr<const ObScript::Program>& program) {
            if (!program)
                return false;
            if (Misc::StringUtils::ciEqual(event, "onactivate") && !actionReference.isNull())
            {
                if (auto* state = referenceState(self))
                    state->mCustomState["obscript.last_activator"] = actionReference.serialize();
            }
            if (Misc::StringUtils::ciEqual(event, "onload"))
            {
                if (std::none_of(program->mEntryPoints.begin(), program->mEntryPoints.end(),
                        [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "onload"); }))
                    return false;
                Instance& instance = instanceFor(*program, self);
                // Restoring the saved scene continues its current visit. A later
                // return after the reference leaves the active scene starts a new visit.
                const auto previous = instance.mLastLoadedUpdate;
                instance.mLastLoadedUpdate = mObjectUpdate;
                if (!previous && mObjectUpdate == 1 && instance.mOnLoadFired)
                    return false;
                if (previous && mObjectUpdate - *previous <= 1)
                    return false;
                instance.mOnLoadFired = true;
            }
            return execute(program, self, self, event, actionReference, filter);
        };
        const bool listHandled = dispatch(levelledPlacementScript(self));
        return dispatch(scriptFor(self)) || listHandled;
    }

    void OblivionScriptManager::dispatchWeaponHit(const Ptr& victim, const Ptr& attacker, const ESM::FormKey& weapon)
    {
        const auto target = keyFor(victim);
        const auto source = keyFor(attacker);
        if (attacker == mWorld.getPlayerPtr() && (victim.getType() == ESM::REC_NPC_4 || victim.getType() == ESM::REC_CREA4)
            && !victim.getClass().getCreatureStats(victim).isDead())
            mWorld.recordOblivionPlayerFactionOffense(target, ESM4::FactionFlag::PlayerAttack);
        dispatchObjectEvent(target, "onhit", source);
        if (!weapon.isNull())
            dispatchObjectEvent(target, "onhitwith", source, weapon);
    }

    bool OblivionScriptManager::dispatchBaseEvent(
        const ESM::FormKey& base, std::string_view event, const ESM::FormKey& actionReference)
    {
        requireMutableRuntime();
        const auto found = mBaseScripts.find(base);
        return found != mBaseScripts.end()
            && execute(found->second, base, base, event, actionReference);
    }

    bool OblivionScriptManager::dispatchActivation(const Ptr& self, const Ptr& actionReference)
    {
        requireMutableRuntime();
        const ESM::FormKey key = keyFor(self);
        if (mSuppressedActivations.contains(key))
            return false;
        return dispatchObjectEvent(self, "onactivate", actionReference);
    }

    bool OblivionScriptManager::dispatchInventoryEquip(const Ptr& actor, const Ptr& item)
    {
        requireMutableRuntime();
        if (actor.isEmpty() || actor != mWorld.getPlayerPtr() || item.isEmpty())
            return false;
        // A book's OnEquip can request its default reading action with Activate.
        // That action opens the book without sending another OnEquip to the same item.
        if (item.getType() == ESM::REC_BOOK ? mSuppressedActivations.contains(keyFor(item))
                                          : !actor.getClass().getInventoryStore(actor).isEquipped(item))
            return false;
        return dispatchInventoryEvent(actor, item, "onequip", actor);
    }

    std::function<void()> OblivionScriptManager::prepareInventoryUnequip(const Ptr& actor, const Ptr& item)
    {
        if (actor != mWorld.getPlayerPtr()) return {};
        const auto owner = item.getCellRef().getNativeScriptOwner();
        if (owner.isNull()) return {};
        const auto program = scriptFor(item);
        if (!program || std::none_of(program->mEntryPoints.begin(), program->mEntryPoints.end(),
                [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "onunequip"); }))
            return {};

        // A removal can retire the inventory owner before events are delivered.
        const auto found = mInstances.find({program->mUnit.serialize(), owner});
        auto locals = found == mInstances.end() ? ObScript::VirtualMachine::makeLocals(*program)
                                               : found->second.mLocals;
        return [this, program, owner, locals = std::move(locals)]() mutable {
            const auto player = mWorld.getPlayerPtr();
            const auto remaining = ptrFor(owner);
            if (!remaining.isEmpty() && player.getClass().getInventoryStore(player).isEquipped(remaining))
                return; // The same instance stayed equipped during a slot change.
            execute(program, owner, owner, "onunequip", keyFor(player), {}, remaining.isEmpty() ? &locals : nullptr);
        };
    }

    bool OblivionScriptManager::hasActorPackageEvent(
        const ESM::FormKey& actor, const ESM::FormKey& base, std::string_view event) const
    {
        const auto handles = [&](const std::shared_ptr<const ObScript::Program>& program) {
            return program && std::any_of(program->mEntryPoints.begin(), program->mEntryPoints.end(),
                [&](const auto& entry) {
                    return Misc::StringUtils::ciEqual(oblivionEventName(entry.mEvent), oblivionEventName(event));
                });
        };
        if (handles(levelledPlacementScript(actor))) return true;
        if (const auto override = mWorld.getOblivionReferenceScriptOverride(actor))
        {
            const auto found = mScripts.find(*override);
            return found != mScripts.end() && handles(found->second);
        }
        const auto found = mBaseScripts.find(base);
        return found != mBaseScripts.end() && handles(found->second);
    }

    const std::set<ESM::FormKey>& OblivionScriptManager::playerScriptedAbilities() const
    {
        static const std::set<ESM::FormKey> empty;
        return mWorld.mOblivionRuntimeState ? mWorld.mOblivionRuntimeState->mPlayerScriptedAbilities : empty;
    }

    static bool isPlayerSpellbookEntry(const ESM4::Spell& spell)
    {
        return !(spell.mFlags & ESM4::Rec_Deleted) && spell.mData && !spell.mEffects.empty()
            && (spell.mData->mType == 0 || spell.mData->mType == 2 || spell.mData->mType == 3);
    }

    static bool isPlayerPassiveValueAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.empty())
            return false;
        return std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
            if (effect.mRange || effect.mArea || effect.mDuration || effect.mScriptEffect)
                return false;
            switch (effect.mId)
            {
                case ESM::fourCC("FOAT"):
                case ESM::fourCC("DRAT"):
                    return effect.mActorValue < 8;
                case ESM::fourCC("DRHE"):
                case ESM::fourCC("FOHE"):
                    return effect.mActorValue == 8;
                case ESM::fourCC("FOSP"):
                    return effect.mActorValue == 9;
                case ESM::fourCC("FOSK"):
                    return effect.mActorValue >= 12 && effect.mActorValue <= 32;
                case ESM::fourCC("STMA"):
                case ESM::fourCC("WKFI"):
                case ESM::fourCC("WKFR"):
                case ESM::fourCC("WKMA"):
                case ESM::fourCC("WKPO"):
                case ESM::fourCC("WKSH"):
                    return true;
                default:
                    return false;
            }
        });
    }

    static bool isElementalShield(std::uint32_t code)
    {
        return code == ESM::fourCC("FISH") || code == ESM::fourCC("FRSH") || code == ESM::fourCC("LISH");
    }

    static bool isNonPlayerScriptedPassiveValueAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.empty())
            return false;
        if (const auto health = resolveOblivionHealthAbility(spell); health && health->mHasParalysisResistance)
            return true;
        const auto& first = spell.mEffects.front();
        if (spell.mEffects.size() == 1 && !first.mRange && !first.mArea && !first.mDuration && !first.mScriptEffect
            && ((first.mId == ESM::fourCC("FOAT") && first.mActorValue < 8)
                || (first.mId == ESM::fourCC("FOSP") && first.mActorValue == 9)
                || (first.mId == ESM::fourCC("RFLC") && first.mActorValue == 53)
                || (first.mId == ESM::fourCC("REDG") && first.mActorValue == 59)
                || (first.mId == ESM::fourCC("FISH") && first.mActorValue == 61)
                || (first.mId == ESM::fourCC("FRSH") && first.mActorValue == 62)
                || (first.mId == ESM::fourCC("LISH") && first.mActorValue == 68)))
            return true;
        if (spell.mEffects.size() == 1 && (first.mId == ESM::fourCC("CHML") || first.mId == ESM::fourCC("INVI")))
            return true;
        if (std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
                return !effect.mRange && !effect.mArea && !effect.mDuration && !effect.mScriptEffect
                    && ((effect.mId == ESM::fourCC("RSMA") && effect.mActorValue == 64)
                        || (effect.mId == ESM::fourCC("RSPA") && effect.mActorValue == 66));
            }))
            return true;
        if (spell.mFormKey == ESM::FormKey::content("Knights.esp", 0xe07))
            return spell.mEffects.size() == 1 && first.mId == ESM::fourCC("WKFI");
        return spell.mFormKey == ESM::FormKey::content("Knights.esp", 0xe02)
            && std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
                   return (effect.mId == ESM::fourCC("FOAT") && effect.mActorValue < 8)
                       || (effect.mId == ESM::fourCC("FOSK") && effect.mActorValue >= 12 && effect.mActorValue <= 32);
               });
    }

    bool OblivionScriptManager::supportsScriptedAbility(const ESM4::Spell& spell) const
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.empty())
            return false;
        if (spell.mFormKey == ESM::FormKey::content("Knights.esp", 0xe26))
        {
            const auto& effect = spell.mEffects.front();
            return spell.mEffects.size() == 1 && effect.mId == ESM::fourCC("DGFA") && effect.mActorValue == 10
                && !effect.mRange && !effect.mArea && !effect.mDuration && effect.mMagnitude && !effect.mScriptEffect;
        }
        if (spell.mFormKey == sAgnonFlameSpell)
        {
            const auto& effect = spell.mEffects.front();
            const auto script = mScripts.find(sAgnonFlameEffect);
            if (spell.mEffects.size() != 1 || effect.mId != ESM::fourCC("SEFF") || effect.mRange
                || effect.mArea || effect.mMagnitude || effect.mDuration || !effect.mScriptEffect
                || effect.mScriptEffect->mScript != sAgnonFlameEffect || script == mScripts.end()
                || script->second->mUnit.mContext != ObScript::ExecutionContext::Effect)
                return false;
            const auto& entries = script->second->mEntryPoints;
            return entries.size() == 3 && std::ranges::all_of(
                std::array{ sScriptEffectStart, sScriptEffectUpdate, sScriptEffectFinish }, [&](auto event) {
                    return std::ranges::any_of(entries, [&](const ObScript::EntryPoint& entry) {
                        return entry.mRuntimeArguments.empty() && Misc::StringUtils::ciEqual(entry.mEvent, event);
                    });
                });
        }
        return std::ranges::all_of(spell.mEffects, [&](const ESM4::SpellEffect& effect) {
            if (effect.mRange != 0 || effect.mId != ESM::fourCC("SEFF") || !effect.mScriptEffect)
                return false;
            const auto program = mScripts.find(effect.mScriptEffect->mScript);
            return program != mScripts.end() && program->second->mUnit.mContext == ObScript::ExecutionContext::Effect
                && program->second->mEntryPoints.empty();
        });
    }

    bool OblivionScriptManager::hasInventoryAddEvent(const ESM::FormKey& base) const
    {
        const auto found = mBaseScripts.find(base);
        return found != mBaseScripts.end()
            && std::any_of(found->second->mEntryPoints.begin(), found->second->mEntryPoints.end(),
                [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "onadd"); });
    }

    bool OblivionScriptManager::hasMiscInventoryFrameEvent(const ESM::FormKey& base) const
    {
        const auto found = mBaseScripts.find(base);
        return found != mBaseScripts.end() && mStore.search<ESM4::MiscItem>(base)
            && std::ranges::any_of(found->second->mEntryPoints, [](const auto& entry) {
                return Misc::StringUtils::ciEqual(entry.mEvent, "gamemode")
                    || Misc::StringUtils::ciEqual(entry.mEvent, "menumode");
            });
    }

    bool OblivionScriptManager::hasStatelessInventoryEvents(const ESM::FormKey& base) const
    {
        const auto found = mBaseScripts.find(base);
        if (found == mBaseScripts.end() || !found->second->mLocals.empty())
            return false;
        const auto& entries = found->second->mEntryPoints;
        const bool bookActivation = mStore.search<ESM4::Book>(base)
            && std::any_of(entries.begin(), entries.end(),
                [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "onactivate"); });
        return (hasInventoryAddEvent(base) || bookActivation)
            && std::all_of(entries.begin(), entries.end(), [bookActivation](const auto& entry) {
                return Misc::StringUtils::ciEqual(entry.mEvent, "onadd")
                    || Misc::StringUtils::ciEqual(entry.mEvent, "onequip")
                    || (bookActivation && Misc::StringUtils::ciEqual(entry.mEvent, "onactivate"));
            });
    }

    bool OblivionScriptManager::hasOnlyInventoryEvents(const ESM::FormKey& base) const
    {
        const auto found = mBaseScripts.find(base);
        if (found == mBaseScripts.end() || found->second->mEntryPoints.empty())
            return false;
        return std::ranges::all_of(found->second->mEntryPoints, [](const auto& entry) {
            return Misc::StringUtils::ciEqual(entry.mEvent, "onadd") || Misc::StringUtils::ciEqual(entry.mEvent, "onequip");
        });
    }

    bool OblivionScriptManager::dispatchInventoryAdd(const Ptr& actor, const Ptr& item)
    {
        requireMutableRuntime();
        // The publisher assigns identity before insertion so separately acquired
        // scripted ingredients cannot merge and share their persistent locals.
        if (item.isEmpty() || item.getCellRef().getNativeScriptOwner().isNull()) return false;
        return dispatchInventoryEvent(actor, item, "onadd", actor);
    }

    Ptr OblivionScriptManager::dispatchLootedItem(const Ptr& source, const Ptr& item)
    {
        requireMutableRuntime();
        const Ptr player = mWorld.getPlayerPtr();
        if (player.isEmpty() || source == player || item.getContainerStore() != &player.getClass().getInventoryStore(player))
            return item;
        // OnDrop filters against the previous container. The committed Player
        // stack owns both callbacks and their locals, including across a save.
        const SafePtr transferred(item);
        dispatchInventoryEvent(player, item, "ondrop", source);
        dispatchInventoryEvent(player, transferred.ptrOrEmpty(), "onadd", player);
        return transferred.ptrOrEmpty();
    }

    bool OblivionScriptManager::dispatchInventoryEvent(const Ptr& actor, const Ptr& item,
        std::string_view event, const Ptr& actionReference)
    {
        requireMutableRuntime();
        // An exact Player-owned singleton. Its identity is neither the item
        // base nor the containing actor, including during nested event calls.
        if (actor != mWorld.getPlayerPtr() || item.isEmpty() || item.getCellRef().getCount() != 1)
            return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto native = OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId());
        const auto* id = native.getIf<ESM::FormId>();
        if (!id) return false;
        const auto base = mResolver.toFormKey(*id);
        const auto found = mBaseScripts.find(base);
        if (found == mBaseScripts.end()) return false;
        const auto program = found->second;
        if (!std::any_of(program->mEntryPoints.begin(), program->mEntryPoints.end(), [&](const auto& entry) {
                return Misc::StringUtils::ciEqual(entry.mEvent, event)
                    || (event == "onequip" && Misc::StringUtils::ciEqual(entry.mEvent, "onunequip"));
            })) return false;
        auto key = item.getCellRef().getNativeScriptOwner();
        if (key.isNull())
        {
            if (!mWorld.mNextOblivionDynamicSerial
                || mWorld.mNextOblivionDynamicSerial == std::numeric_limits<std::uint64_t>::max())
                throw std::runtime_error("Native inventory script identity exhausted");
            key = ESM::FormKey::dynamic("inventory-script", mWorld.mNextOblivionDynamicSerial);
            item.getCellRef().setNativeScriptOwner(key);
            ++mWorld.mNextOblivionDynamicSerial;
        }
        if (event != "gamemode" && event != "menumode")
            Log(Debug::Info) << "M7 inventory " << event.substr(2)
                << " event: item=" << base.serialize()
                << " self=" << key.serialize() << " container=" << keyFor(actor).serialize();
        // execute/instanceFor retain locals by the actual item identity. Script
        // callbacks may unequip the item; no borrowed slot iterator survives.
        return execute(program, key, key, event, keyFor(actionReference));
    }

    void OblivionScriptManager::retireConsumedInventoryOwner(const ESM::FormKey& owner)
    {
        // RemoveItem can run from the removed item's own script. Its locals
        // remain borrowed by the VM until the outermost dispatch returns.
        if (mDepth)
        {
            mDiscardedItemScripts.push_back(owner);
            return;
        }
        for (auto it = mInstances.begin(); it != mInstances.end(); )
            if (it->first.mContext == owner) it = mInstances.erase(it);
            else ++it;
    }

    struct OblivionScriptManager::PreparedItemScriptTransfer::Data
    {
        OblivionScriptManager* mOwner;
        std::weak_ptr<const char> mIdentity;
        InstanceKey mSource, mTarget;
        Instance mExpected;
        std::map<InstanceKey, Instance> mPrepared;
        bool mFresh = false;
        bool mConsumed = false;
    };

    OblivionScriptManager::PreparedItemScriptTransfer::PreparedItemScriptTransfer(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    OblivionScriptManager::PreparedItemScriptTransfer::~PreparedItemScriptTransfer() = default;

    bool OblivionScriptManager::PreparedItemScriptTransfer::isValid() const noexcept
    {
        if (!mData || mData->mConsumed || mData->mIdentity.expired()) return false;
        const auto& d = *mData;
        if (d.mOwner->mDepth || d.mOwner->mRetainedRuntime || d.mPrepared.size() != 1
            || d.mOwner->mInstances.contains(d.mTarget)) return false;
        for (const auto& [key, instance] : d.mOwner->mInstances)
            if (key.mContext == d.mTarget.mContext
                || (key.mContext == d.mSource.mContext && key.mUnit != d.mSource.mUnit)) return false;
        const auto found = d.mOwner->mInstances.find(d.mSource);
        if (d.mFresh) return found == d.mOwner->mInstances.end();
        return found != d.mOwner->mInstances.end()
            && found->second.mLocals == d.mExpected.mLocals
            && found->second.mOnLoadFired == d.mExpected.mOnLoadFired;
    }

    bool OblivionScriptManager::PreparedItemScriptTransfer::commit() noexcept
    {
        if (!isValid()) return false;
        auto& d = *mData;
        // Compatible map allocators transfer the already allocated node.
        d.mOwner->mInstances.merge(d.mPrepared);
        if (!d.mFresh) d.mOwner->mInstances.erase(d.mSource);
        d.mConsumed = true;
        return true;
    }

    std::unique_ptr<OblivionScriptManager::PreparedItemScriptTransfer>
    OblivionScriptManager::prepareItemScriptTransfer(
        const ESM::FormKey& base, const ESM::FormKey& from, const ESM::FormKey& to,
        bool initializeStateless)
    {
        requireMutableRuntime();
        if (mDepth || mRetainedRuntime || to.isNull() || from == to
            || (initializeStateless ? !from.isNull() || !hasStatelessInventoryEvents(base) : from.isNull())
            || ESM::FormKey::deserialize(from.serialize()) != from
            || ESM::FormKey::deserialize(to.serialize()) != to)
            throw std::invalid_argument("item script transfer requires distinct idle owners");
        const auto program = mBaseScripts.find(base);
        if (program == mBaseScripts.end() || (!hasInventoryAddEvent(base) && !hasStatelessInventoryEvents(base)
                && !hasMiscInventoryFrameEvent(base)))
            throw std::invalid_argument("item script transfer requires a supported inventory lifecycle");
        auto data = std::make_unique<PreparedItemScriptTransfer::Data>();
        data->mOwner = this;
        data->mSource = {program->second->mUnit.serialize(), from};
        data->mTarget = {program->second->mUnit.serialize(), to};
        const auto source = mInstances.find(data->mSource);
        // A placed item may be picked up before its first world script tick.
        // Carry its existing locals when present, or prepare its initial layout.
        data->mFresh = source == mInstances.end();
        if (data->mFresh && !initializeStateless && !from.isContent())
            throw std::invalid_argument("item script transfer source instance is missing");
        for (const auto& [key, instance] : mInstances)
            if (key.mContext == to || (key.mContext == from && key.mUnit != data->mSource.mUnit))
                throw std::invalid_argument("item script transfer has another owner/unit");
        if (data->mFresh)
            data->mExpected.mLocals = ObScript::VirtualMachine::makeLocals(*program->second);
        else
            data->mExpected = source->second;
        data->mPrepared.emplace(data->mTarget, data->mExpected);
        if (!mItemTransferIdentity) mItemTransferIdentity = std::make_shared<const char>();
        data->mIdentity = mItemTransferIdentity;
        return std::unique_ptr<PreparedItemScriptTransfer>(new PreparedItemScriptTransfer(std::move(data)));
    }

    OblivionScriptManager::ScopedReferenceQueries::ScopedReferenceQueries(OblivionScriptManager& owner)
        : mOwner(owner)
        , mPrevious(owner.mReferenceQueries)
    {
        if (owner.mWorld.mOblivionRuntimeState)
            mIndex.emplace(owner.mWorld.mOblivionRuntimeState->mReferences);
        owner.mReferenceQueries = this;
    }

    OblivionScriptManager::ScopedReferenceQueries::~ScopedReferenceQueries()
    {
        mOwner.mReferenceQueries = mPrevious;
    }

    void OblivionScriptManager::update(double secondsPassed)
    {
        requireMutableRuntime();
        if (!mWorld.mOblivionRuntimeState)
        {
            try
            {
                mWorld.mOblivionRuntimeState
                    = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 runtime-state capture failed during script update: " << error.what();
                throw;
            }
        }
        // Script commands keep reference identities immutable; insertion and
        // save/restore can replace their vector. Every consumer validates the
        // borrowed view before use, just like the low-process AI batch.
        ScopedReferenceQueries queries(*this);
        updateEffectVisuals(std::max(0.0, secondsPassed));
        mWorld.mLastOblivionScriptSeconds = secondsPassed;
        if (secondsPassed > 0 && (mElapsed == 0 || std::floor(mElapsed * 4) != std::floor((mElapsed + secondsPassed) * 4)))
            discoverMapMarkers();
        mElapsed += secondsPassed;
        for (auto speech = mNativeSpeech.begin(); speech != mNativeSpeech.end();)
        {
            NativeSpeech& current = speech->second;
            current.mRemaining -= std::max(0.0, secondsPassed);
            if (current.mRemaining > 0)
            {
                ++speech;
                continue;
            }
            const Ptr speaker = ptrFor(speech->first);
            if (++current.mIndex >= current.mResponses.size() || speaker.isEmpty())
            {
                speech = mNativeSpeech.erase(speech);
                continue;
            }
            const auto& [file, duration] = current.mResponses[current.mIndex];
            current.mRemaining = duration;
            MWBase::Environment::get().getSoundManager()->say(speaker, VFS::Path::Normalized(file));
            showSpeechSubtitle(current.mInfo, current.mIndex, speaker);
            ++speech;
        }
        ++mObjectUpdate;
        if (mObjectUpdate == 1)
        {
            resumeObeliskActivations();
            resumeGatekeeperAssembly();
            restoreSheogorathAfterAccession();
            // Earlier saves can have the carry stage even though AddSpell was
            // deferred. A flame already transferred to either torch was spent.
            const auto quest = mQuests.find(sColdFlameQuest);
            if (quest != mQuests.end() && quest->second.mRunning && quest->second.mStage >= 190
                && quest->second.mStage < 200 && !playerScriptedAbilities().contains(sAgnonFlameSpell)
                && mWorld.getOblivionReferenceEnabled(ESM::FormKey::content("oblivion.esm", 0x06d428)) == false
                && mWorld.getOblivionReferenceEnabled(ESM::FormKey::content("oblivion.esm", 0x06d429)) == false)
            {
                const auto* spell = mStore.search<ESM4::Spell>(sAgnonFlameSpell);
                if (spell && supportsScriptedAbility(*spell) && !mWorld.getPlayerPtr().isEmpty())
                {
                    const auto player = keyFor(mWorld.getPlayerPtr());
                    call("AddSpell", ObScript::ReferenceValue{ player, {} },
                        { ObScript::ReferenceValue{ sAgnonFlameSpell, {} } }, {}, {});
                }
            }
        }
        updateConversations();
        runScheduledEvents();

        const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        const bool gameMode = !windows || !windows->isGuiMode();
        if (gameMode && secondsPassed > 0)
        {
            if (playerScriptedAbilities().contains(sAgnonFlameSpell))
            {
                const auto player = keyFor(mWorld.getPlayerPtr());
                execute(mScripts.at(sAgnonFlameEffect), player, player, sScriptEffectUpdate, player);
            }
            updateSummonHaskill(secondsPassed);
            updateHerdirTorture(secondsPassed);
            updateStartFinishEffect(sVoiceOfSheogorathScript, ESM::FormKey::dynamic("player", 1), secondsPassed);
            updateStartFinishEffect(sXeddefenEmbraceScript, sXeddefenPriest, secondsPassed);
            updateMazaddhaAppointment();
            if (const auto quest = mQuests.find(sLadyOfParanoia);
                quest != mQuests.end() && quest->second.mRunning && quest->second.mStage == 130)
            {
                static const auto syl = ESM::FormKey::content("oblivion.esm", 0x0131c5);
                const auto prisoner = ptrFor(sMuurine);
                // Older builds consumed the switch's timer after deferring all
                // three Cast commands. Resume at that discharge boundary.
                if (!prisoner.isEmpty() && prisoner.isInCell()
                    && mWorld.mWorldScene->isCellActive(*prisoner.getCell())
                    && prisoner.getRefData().isEnabled() && !prisoner.getClass().getCreatureStats(prisoner).isDead()
                    && numericScriptValue(loadScriptLocal(syl, "Speech")) == -1
                    && std::ranges::none_of(mWorld.mOblivionRuntimeState->mNativeMagicProjectiles,
                        [](const auto& entry) { return entry.second.mSource == sExecutionShock; }))
                {
                    for (const auto name : { "SE05SpellMarker1", "SE05SpellMarker2", "SE05SpellMarker3" })
                        if (const auto marker = mStore.findEsm4FormKey(name))
                            mWorld.castOblivionEnvironmentalFire(ptrFor(*marker), sExecutionShock, sMuurine);
                }
            }
        }
        const auto frameEvent = gameMode ? "gamemode" : "menumode";
        for (const auto& [questKey, scriptKey] : mQuestScripts)
        {
            const auto quest = mQuests.find(questKey);
            const auto program = mScripts.find(scriptKey);
            if (quest != mQuests.end() && quest->second.mRunning && program != mScripts.end())
                execute(program->second, questKey, questKey, frameEvent);
        }

        const auto persistentReference = [](const Ptr& ptr) {
            const auto& ref = ptr.getCellRef();
            const auto* placed = ref.getNativeReference();
            const auto* actor = ref.getNativeActor();
            const auto flags = placed ? placed->mFlags : actor ? actor->mFlags : 0;
            return (flags & ESM4::Rec_Persistent) && !(flags & ESM4::Rec_Deleted);
        };
        std::vector<Ptr> objects;
        for (CellStore* cell : mWorld.mWorldScene->getActiveCells())
            cell->forEach([&](const Ptr& ptr) {
                if (ptr.isEmpty() || ptr.mRef->isDeleted())
                    return true;
                if ((ptr.getRefData().isEnabled() || (gameMode && persistentReference(ptr)))
                    && (scriptFor(ptr) || (ptr.getClass().isActor() && levelledPlacementScript(keyFor(ptr)))))
                    objects.push_back(ptr);
                return true;
            });
        std::sort(objects.begin(), objects.end(), [&](const Ptr& left, const Ptr& right) {
            return keyFor(left) < keyFor(right);
        });
        for (const Ptr& ptr : objects)
        {
            if (ptr.mRef->isDeleted())
                continue;
            if (!ptr.getRefData().isEnabled())
            {
                // Persistent references can enable themselves from GameMode before joining the scene.
                if (gameMode && persistentReference(ptr))
                    dispatchObjectEvent(ptr, frameEvent);
                continue;
            }
            if (ptr.getType() == ESM::REC_DOOR4
                && (ptr.get<ESM4::Door>()->mBase->mDoorFlags & ESM4::Door::Flag_OblivionGate))
            {
                const auto gate = keyFor(ptr);
                const auto* state = std::as_const(*this).referenceState(gate);
                if (state && needsOblivionGateCollapse(*state))
                {
                    // The gate's Unequip sequence owns the collapse and its sound key.
                    const bool played = MWBase::Environment::get().getMechanicsManager()->playAnimationGroup(
                        ptr, "unequip", 1, 1, true);
                    persistAnimationState(gate, "unequip", 1, played, true);
                    trace("gate-collapse ref=" + gate.serialize() + " played=" + (played ? "true" : "false"));
                }
            }
            dispatchObjectEvent(ptr, "onload");
            if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                continue;
            dispatchObjectEvent(ptr, frameEvent);
            if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                continue;
            const auto program = scriptFor(ptr);
            if (!program)
                continue;
            for (std::string_view event : { "ontrigger", "ontriggeractor" })
            {
                if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                    break;
                if (std::none_of(program->mEntryPoints.begin(), program->mEntryPoints.end(),
                        [&](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, event); }))
                    continue;
                // Snapshot actor contacts per event. A handler can move the actor
                // or disable the volume before a second handler runs.
                auto overlapping = mWorld.mPhysics->getTriggerActors(ptr);
                std::sort(overlapping.begin(), overlapping.end(), [&](const Ptr& left, const Ptr& right) {
                    return keyFor(left) < keyFor(right);
                });
                for (const Ptr& actor : overlapping)
                {
                    if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                        break;
                    if (!actor.isEmpty() && actor.isInCell() && actor.getRefData().isEnabled() && !actor.mRef->isDeleted())
                        dispatchObjectEvent(ptr, event, actor);
                }
            }
        }
        const Ptr player = mWorld.getPlayerPtr();
        if (!player.isEmpty())
        {
            // Inventory scripts run under the same physical item's identity
            // after pickup. A callback may remove a later item in this list.
            std::vector<ESM::FormKey> owners;
            std::vector<SafePtr> unownedFrameItems;
            for (const auto& item : player.getClass().getInventoryStore(player))
            {
                if (const auto& owner = item.getCellRef().getNativeScriptOwner(); !owner.isNull())
                    owners.push_back(owner);
                else if (item.getCellRef().getCount() == 1)
                {
                    // Older saves can already hold a frame-scripted item without an owner.
                    // Stateless scripts can resume without reconstructing their placed locals.
                    const auto native = OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId());
                    const auto* id = native.getIf<ESM::FormId>();
                    if (!id)
                        continue;
                    const auto base = mResolver.toFormKey(*id);
                    const auto program = mBaseScripts.find(base);
                    if (program != mBaseScripts.end() && program->second->mLocals.empty()
                        && mStore.search<ESM4::MiscItem>(base)
                        && std::ranges::any_of(program->second->mEntryPoints, [&](const auto& entry) {
                            return Misc::StringUtils::ciEqual(entry.mEvent, frameEvent);
                        }))
                        unownedFrameItems.emplace_back(item);
                }
            }
            std::sort(owners.begin(), owners.end());
            for (const auto& owner : owners)
                dispatchInventoryEvent(player, ptrFor(owner), frameEvent, {});
            for (const auto& item : unownedFrameItems)
                dispatchInventoryEvent(player, item.ptrOrEmpty(), frameEvent, {});
        }
        writeRuntimeReport();
    }

    ESM4::RuntimeQuestState& OblivionScriptManager::questState(const ESM::FormKey& key)
    {
        requireMutableRuntime();
        ESM4::RuntimeQuestState& result = mQuests[key];
        result.mQuest = key;
        return result;
    }

    MapMarkerReveals OblivionScriptManager::revealedMapMarkers() const
    {
        MapMarkerReveals result;
        if (mWorld.mOblivionRuntimeState)
            for (const auto& ref : mWorld.mOblivionRuntimeState->mReferences)
                if (const auto it = ref.mCustomState.find(mapMarkerRevealKey); it != ref.mCustomState.end())
                    result.emplace(ref.mKey, static_cast<std::uint8_t>(std::get<std::int64_t>(it->second)));
        return result;
    }

    void OblivionScriptManager::removeAllItems(const Ptr& source, const Ptr& destination, bool retainOwnership)
    {
        const auto player = mWorld.getPlayerPtr();
        const auto isOwner = [&](const Ptr& ptr) {
            return !ptr.isEmpty() && (ptr == player || ptr.getType() == ESM::REC_CONT4 || nativeInventoryOwner(ptr));
        };
        if (!isOwner(source) || source == destination || (!destination.isEmpty() && !isOwner(destination)))
            return;
        const auto sourceKey = keyFor(source);
        const auto destinationKey = keyFor(destination);
        auto* to = destination.isEmpty() ? nullptr : &destination.getClass().getContainerStore(destination);
        if (!mWorld.mOblivionRuntimeState)
            mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
        for (const auto& ptr : {source, destination})
            if (!ptr.isEmpty() && ptr != player && !referenceState(keyFor(ptr)))
                throw std::runtime_error("RemoveAllItems inventory owner has no native state");
        auto before = mWorld.captureOblivionInventory(source);
        auto received = to ? mWorld.captureOblivionInventory(destination) : std::vector<ESM4::RuntimeInventoryItem>{};
        std::vector<ESM4::RuntimeInventoryItem> kept;
        std::vector<ESM::FormKey> discarded;
        ESM::FormKey owner;
        if (to && retainOwnership)
        {
            if (source.getClass().isActor())
            {
                const auto factions = mWorld.getOblivionReferenceFactions(sourceKey);
                const bool evil = !factions.empty() && std::ranges::all_of(factions, [&](const auto& entry) {
                    const auto* faction = mStore.get<ESM4::Faction>().search(ESM::FormId::fromUint32(entry.faction));
                    return faction && faction->has(ESM4::FactionFlag::Evil);
                });
                if (!evil) owner = mWorld.getOblivionReferenceBaseKey(sourceKey).value_or(ESM::FormKey{});
            }
            else
            {
                const auto containerOwner = source.getCellRef().getOwner();
                if (const auto* id = containerOwner.getIf<ESM::FormId>())
                    owner = mResolver.toFormKey(*id);
            }
        }
        const auto gold = mStore.findEsm4FormKey("Gold001");
        bool removedWeapon = false;
        for (auto item : before)
        {
            const auto id = mResolver.toFormId(item.mBase);
            const auto def = id ? OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id), &mWorld) : std::nullopt;
            const auto* armor = id ? mStore.get<ESM4::Armor>().search(*id) : nullptr;
            const auto* clothing = id ? mStore.get<ESM4::Clothing>().search(*id) : nullptr;
            const bool nonPlayable = (armor && (armor->mGeneralFlags & ESM4::Armor::TES4_NonPlayable))
                || (clothing && ((clothing->mClothingFlags >> 16) & ESM4::Armor::TES4_NonPlayable));
            if (nonPlayable || item.mBoundSource || (source == player && def && def->mQuestItem))
            {
                kept.push_back(std::move(item));
                continue;
            }
            removedWeapon |= (item.mEquippedSlots & (ESM4::InventorySlotWeapon | ESM4::Armor::TES4_Shield)) != 0;
            if (to)
            {
                item.mEquippedSlots = 0;
                item.mHotkey = -1;
                item.mNegativeCount = false;
                if (item.mOwner.isNull() && !owner.isNull() && item.mBase != gold
                    && (!def || def->mType != ESM4::InventoryItemType::Ammunition))
                    item.mOwner = owner;
                received.push_back(std::move(item));
            }
            else if (!item.mScriptOwner.isNull())
                discarded.push_back(item.mScriptOwner);
        }
        if (kept.size() == before.size()) return;
        if (removedWeapon)
            if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull())
                mechanics->cancelOblivionCombatInput(source);

        mDiscardedItemScripts.reserve(mDiscardedItemScripts.size() + discarded.size());
        publishInventoryTransfer(source, destination, kept, received);
        for (auto& key : discarded)
        {
            if (mDepth) mDiscardedItemScripts.push_back(std::move(key));
            else retireConsumedInventoryOwner(key);
        }
        if (source.getClass().isActor())
            source.getClass().getInventoryStore(source).notifyPreparedEquipmentChange();
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(player);
        trace("removeallitems source=" + sourceKey.serialize() + " destination="
            + (to ? destinationKey.serialize() : "none"));
    }

    void OblivionScriptManager::publishInventoryTransfer(const Ptr& source, const Ptr& destination,
        std::vector<ESM4::RuntimeInventoryItem>& kept, std::vector<ESM4::RuntimeInventoryItem>& received)
    {
        const auto player = mWorld.getPlayerPtr();
        auto& from = source.getClass().getContainerStore(source);
        auto* to = destination.isEmpty() ? nullptr : &destination.getClass().getContainerStore(destination);
        // Build both stores and register their replacement items as a single change.
        // Script identities and their locals travel with each exact stack.
        std::vector<Ptr> removed, inserted;
        const auto stage = [&](ContainerStore& target, const auto& items) {
            auto staged = OblivionProfileServices::stageActorInventory(
                OblivionProfileServices::prepareActorInventory(mStore, mResolver, items));
            for (auto ptr : target)
                if (ptr.mRef->mWorldModel) removed.push_back(ptr);
            for (auto ptr : *staged)
            {
                ptr.setContainerStore(&target);
                inserted.push_back(ptr);
            }
            return staged;
        };
        auto sourceAfter = stage(from, kept);
        auto targetAfter = to ? stage(*to, received) : nullptr;
        auto registry = mWorld.getWorldModel().preparePtrReplacement(removed, inserted);
        if (!registry.isValid()) throw std::logic_error("Stale native inventory transfer");
        const auto publish = [](const Ptr& actor, ContainerStore& target, InventoryStore& staged) {
            if (actor.getClass().isActor()) actor.getClass().getInventoryStore(actor).swapPreparedContents(staged);
            else target.swapPreparedContents(staged);
        };
        publish(source, from, *sourceAfter);
        if (to) publish(destination, *to, *targetAfter);
        registry.commit();
        const auto save = [&](const Ptr& ptr, auto& items) {
            if (ptr == player) mWorld.mOblivionRuntimeState->mPlayer.mInventory.swap(items);
            else if (auto* ref = referenceState(keyFor(ptr))) ref->mInventory.swap(items);
        };
        save(source, kept);
        if (to) save(destination, received);
    }

    bool OblivionScriptManager::deliverPackageItem(const Ptr& source, const Ptr& destination,
        const ESM::FormKey& item, int count)
    {
        if (source.isEmpty() || destination.isEmpty() || source == destination || count <= 0
            || !((source.getClass().isActor() && destination.getType() == ESM::REC_CONT4)
                || (source.getType() == ESM::REC_CONT4 && destination.getClass().isActor()))
            || !referenceState(keyFor(source)) || !referenceState(keyFor(destination)))
            return false;
        // Materialize the authored container contents before capturing a previously unopened recipient.
        destination.getClass().getContainerStore(destination);
        auto kept = mWorld.captureOblivionInventory(source);
        auto received = mWorld.captureOblivionInventory(destination);
        if (ESM4::inventoryCount(kept, item) < count
            || ESM4::inventoryCount(received, item) > std::numeric_limits<int>::max() - count)
            return false;
        if (ESM4::transferInventoryItem(kept, received, item, count) != count)
            return false;
        publishInventoryTransfer(source, destination, kept, received);
        const auto actor = source.getClass().isActor() ? source : destination;
        actor.getClass().getInventoryStore(actor).notifyPreparedEquipmentChange();
        trace("package-delivery source=" + keyFor(source).serialize() + " destination=" + keyFor(destination).serialize()
            + " item=" + item.serialize() + " count=" + std::to_string(count));
        return true;
    }

    void OblivionScriptManager::discoverMapMarkers()
    {
        const auto* ai = mWorld.getOblivionAiService();
        const auto player = mWorld.getPlayerPtr();
        if (!ai || player.isEmpty() || !player.isInCell() || !player.getCell()->isExterior())
            return;
        const auto setting = [&](std::string_view name) {
            const auto key = mStore.findEsm4FormKey(name);
            return key ? mStore.search<ESM4::GameSetting>(*key) : nullptr;
        };
        const auto* radius = setting("iMapMarkerRevealDistance");
        const auto* distance = radius ? std::get_if<std::int32_t>(&radius->mData) : nullptr;
        for (const auto& key : ai->nearbyMapMarkers(player, distance ? static_cast<float>(*distance) : 1000.f))
        {
            const auto* marker = mStore.search<ESM4::Reference>(key);
            if (!marker || (marker->mMapMarkerFlags & 3) == 3)
                continue;
            if (const auto* saved = std::as_const(*this).referenceState(key))
            {
                const auto it = saved->mCustomState.find(mapMarkerRevealKey);
                if (saved->mDeleted || (it != saved->mCustomState.end()
                    && ((std::get<std::int64_t>(it->second) | marker->mMapMarkerFlags) & 3) == 3))
                    continue;
            }
            if (!mWorld.getOblivionReferenceEnabled(key, referenceQueryIndex()).value_or(false))
                continue;
            auto* saved = referenceState(key);
            if (!saved)
                continue;
            saved->mCustomState[mapMarkerRevealKey] = std::int64_t(3);
            auto& placesFound = mWorld.mOblivionRuntimeState->mPlayer.mActorValues[ESM4::playerMiscStatKey(7)];
            placesFound = ESM4::addPlayerMiscStat(ESM4::playerMiscStatValue(placesFound), 1);
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            {
                windows->showHudEvent(MWGui::HudEventKind::Discovery, "Discovered  " + marker->mFullName);
            }
            trace("discovered ref=" + key.serialize() + " location=" + marker->mFullName);
        }
    }

    void OblivionScriptManager::setStage(const ESM::FormKey& quest, std::int32_t stage)
    {
        requireMutableRuntime();
        ESM4::RuntimeQuestState& state = questState(quest);
        const auto* definition = mStore.search<ESM4::Quest>(quest);
        // A returned quest item may set an earlier stage again. The native
        // command only restarts a finished quest if it allows repeat stages.
        if (!state.mRunning)
            state.mRunning = !definition || (definition->mData.flags & ESM4::Quest::Flag_AllowRepeatStages)
                || !isOblivionQuestFinished(mWorld, *this, *definition, state);
        // Native Quest+5C retains the highest reached stage, including while
        // a result script synchronously assures an earlier prerequisite.
        state.mStage = std::max(state.mStage, stage);
        const auto insert = std::lower_bound(state.mCompletedStages.begin(), state.mCompletedStages.end(), stage);
        const bool completed = insert != state.mCompletedStages.end() && *insert == stage;
        if (!completed)
        {
            state.mCompletedStages.insert(insert, stage);
            if (quest == sLadyOfParanoia && stage == 80)
                storeScriptLocal(quest, "DayCheck", std::int64_t(mWorld.getGlobalInt(Globals::sDaysPassed)));
            if (auto* ai = mWorld.getOblivionAiService())
                ai->questStageChanged(quest);
        }
        trace("setstage quest=" + quest.serialize() + " stage=" + std::to_string(stage));
        if (completed && (!definition || !(definition->mData.flags & ESM4::Quest::Flag_AllowRepeatStages)))
            return;
        // Select entries before any result script can change another entry's conditions.
        std::vector<std::uint32_t> eligible;
        if (definition)
            if (auto update = evaluateOblivionStageEntries(mWorld, *this, *definition, stage, eligible);
                update && std::ranges::find(state.mJournal, *update) == state.mJournal.end())
            {
                const bool visible = !update->mEntries.empty();
                const bool first = std::ranges::none_of(state.mJournal, [](const auto& entry) { return !entry.mEntries.empty(); });
                state.mJournal.push_back(std::move(*update));
                if (visible)
                    if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    {
                        const bool finished = isOblivionQuestFinished(mWorld, *this, *definition, state);
                        const char* label = finished ? "Quest complete" : first ? "Quest started" : "Quest updated";
                        windows->showHudEvent(MWGui::HudEventKind::Quest, std::string(label) + "  " + definition->mQuestName);
                    }
            }
        if (const auto programs = mQuestResults.find(quest); programs != mQuestResults.end())
            for (const auto& program : programs->second)
                if (program->mUnit.mStage == stage
                    && (!program->mUnit.mStageEntry || std::ranges::binary_search(eligible, *program->mUnit.mStageEntry)))
                    execute(program, quest, quest, "__result");
    }

    void OblivionScriptManager::dispatchDialogueResponseResult(const ESM::FormKey& info, const Ptr& actor)
    {
        requireMutableRuntime();
        const auto* definition = mStore.search<ESM4::DialogInfo>(info);
        if (!definition || !ESM4::dialogueResponseRunsResult(definition->mInfoFlags, !actor.isEmpty()))
            return;
        if (mWorld.getScriptsEnabled())
            dispatchDialogueResult(info, 0, actor);
        // Result code can alter runtime state. History belongs after that VM
        // attempt, including its diagnosed failure/missing-code exits.
        definition = mStore.search<ESM4::DialogInfo>(info);
        if (definition && ESM4::dialogueResultMarksSpoken(definition->mInfoFlags))
            markSpokenDialogueInfo(info);
    }

    void OblivionScriptManager::dispatchDialogueResult(
        const ESM::FormKey& info, std::uint32_t ordinal, const Ptr& actor)
    {
        requireMutableRuntime();
        const auto found = mDialogueResults.find(info);
        if (found == mDialogueResults.end())
            return;
        for (const auto& program : found->second)
            if (program->mUnit.mOrdinal == ordinal)
                execute(program, info, keyFor(actor), "__result", keyFor(actor));
    }

    void OblivionScriptManager::dispatchEffect(
        const ESM::FormKey& script, std::string_view event, const Ptr& target, const Ptr& caster)
    {
        requireMutableRuntime();
        const auto found = mScripts.find(script);
        if (found != mScripts.end())
        {
            ESM::FormKey targetKey = keyFor(target);
            if (targetKey.isNull())
                targetKey = script;
            execute(found->second, targetKey, targetKey, event, keyFor(caster));
        }
    }

    void OblivionScriptManager::updateCreatureWaterHealing(const Ptr& actor, bool alive)
    {
        if (!mWorld.getScriptsEnabled() || actor.getType() != ESM::REC_CREA4)
            return;
        const auto self = keyFor(actor);
        const auto& spells = mStore.get<ESM4::Spell>();
        for (const auto id : actor.get<ESM4::Creature>()->mBase->mSpell)
        {
            const auto* spell = spells.search(id);
            const auto script = spell ? resolveOblivionWaterHealingScript(mStore, *spell) : std::nullopt;
            if (!script)
                continue;
            const auto found = mScripts.find(*script);
            if (found == mScripts.end())
                continue;
            const auto& program = found->second;
            const InstanceKey instance{program->mUnit.serialize(), self};
            const bool started = mInstances.contains(instance);
            if (alive && !isActorSpellRemoved(self, spell->mFormKey))
            {
                if (!started)
                    execute(program, self, self, "scripteffectstart", self);
                execute(program, self, self, "scripteffectupdate", self);
            }
            else if (started)
            {
                execute(program, self, self, "scripteffectfinish", self);
                mInstances.erase(instance);
            }
        }
    }

    bool OblivionScriptManager::supportsSummonHaskill() const
    {
        const auto found = mScripts.find(sSummonHaskillScript);
        if (found == mScripts.end() || found->second->mUnit.mContext != ObScript::ExecutionContext::Effect)
            return false;
        const auto& entries = found->second->mEntryPoints;
        return entries.size() == 3
            && std::ranges::all_of(
                std::array{ sScriptEffectStart, sScriptEffectUpdate, sScriptEffectFinish }, [&](auto event) {
                    return std::ranges::any_of(entries, [&](const ObScript::EntryPoint& entry) {
                        return entry.mRuntimeArguments.empty() && Misc::StringUtils::ciEqual(entry.mEvent, event);
                    });
                });
    }

    void OblivionScriptManager::dispatchSummonHaskill(const ESM4::SpellEffect& effect)
    {
        requireMutableRuntime();
        if (!mWorld.getScriptsEnabled() || !supportsSummonHaskill())
            return;
        const auto& program = mScripts.at(sSummonHaskillScript);
        const auto player = keyFor(mWorld.getPlayerPtr());
        const InstanceKey key{ program->mUnit.serialize(), player };
        auto& instance = instanceFor(*program, player);
        if (instance.mTimedEffect)
        {
            // Let the authored greeting guard handle an immediate recast while
            // preserving the timer and locals of the running effect.
            auto locals = ObScript::VirtualMachine::makeLocals(*program);
            execute(program, player, player, sScriptEffectStart, player, {}, &locals);
        }
        else
        {
            instance.mLocals = ObScript::VirtualMachine::makeLocals(*program);
            instance.mTimedEffect = ESM4::RuntimeTimedScriptEffect{ sSummonHaskillSpell, double(effect.mDuration) };
            execute(program, player, player, sScriptEffectStart, player);
        }
        if (instance.mTimedEffect->mRemainingSeconds == 0)
        {
            execute(program, player, player, sScriptEffectFinish, player);
            mInstances.erase(key);
        }
    }

    void OblivionScriptManager::updateSummonHaskill(double secondsPassed)
    {
        const auto found = mScripts.find(sSummonHaskillScript);
        if (found == mScripts.end())
            return;
        const auto& program = found->second;
        const auto player = keyFor(mWorld.getPlayerPtr());
        const auto active = mInstances.find(InstanceKey{ program->mUnit.serialize(), player });
        if (active == mInstances.end() || !active->second.mTimedEffect)
            return;
        auto& remaining = active->second.mTimedEffect->mRemainingSeconds;
        if (remaining > 0)
        {
            remaining = std::max(0.0, remaining - secondsPassed);
            execute(program, player, player, sScriptEffectUpdate, player);
        }
        if (remaining == 0)
        {
            execute(program, player, player, sScriptEffectFinish, player);
            mInstances.erase(active);
        }
    }

    bool OblivionScriptManager::supportsHerdirTorture() const
    {
        return supportsStartFinishEffect(sHerdirTortureScript);
    }

    bool OblivionScriptManager::supportsVoiceOfSheogorath() const
    {
        return supportsStartFinishEffect(sVoiceOfSheogorathScript);
    }

    bool OblivionScriptManager::supportsStartFinishEffect(const ESM::FormKey& script) const
    {
        const auto found = mScripts.find(script);
        if (found == mScripts.end() || found->second->mUnit.mContext != ObScript::ExecutionContext::Effect)
            return false;
        const auto& entries = found->second->mEntryPoints;
        return entries.size() == 2
            && std::ranges::all_of(std::array{ sScriptEffectStart, sScriptEffectFinish }, [&](auto event) {
                   return std::ranges::any_of(entries, [&](const ObScript::EntryPoint& entry) {
                       return entry.mRuntimeArguments.empty() && Misc::StringUtils::ciEqual(entry.mEvent, event);
                   });
               });
    }

    bool OblivionScriptManager::dispatchHerdirTorture(const ESM4::SpellEffect& effect, const Ptr& target)
    {
        requireMutableRuntime();
        if (!mWorld.getScriptsEnabled() || !target.getRefData().isEnabled() || target.getCellRef().getCount() <= 0
            || !supportsHerdirTorture())
            return false;
        const auto program = mScripts.at(sHerdirTortureScript);
        const auto victim = keyFor(target);
        auto& instance = instanceFor(*program, victim);
        if (instance.mTimedEffect)
            return false;
        instance.mLocals = ObScript::VirtualMachine::makeLocals(*program);
        instance.mTimedEffect = ESM4::RuntimeTimedScriptEffect{ sHerdirTortureSpell, double(effect.mDuration) };
        execute(program, victim, victim, sScriptEffectStart, sHerdirReference);
        return true;
    }

    bool OblivionScriptManager::supportsXeddefenEmbrace() const
    {
        const auto found = mScripts.find(sXeddefenEmbraceScript);
        if (found == mScripts.end() || found->second->mUnit.mContext != ObScript::ExecutionContext::Effect)
            return false;
        const auto& entries = found->second->mEntryPoints;
        return entries.size() == 1 && entries.front().mRuntimeArguments.empty()
            && Misc::StringUtils::ciEqual(entries.front().mEvent, sScriptEffectFinish);
    }

    void OblivionScriptManager::dispatchXeddefenEmbrace(const ESM4::SpellEffect& effect, const Ptr& target)
    {
        requireMutableRuntime();
        if (!mWorld.getScriptsEnabled() || !target.getRefData().isEnabled() || target.getCellRef().getCount() <= 0
            || !supportsXeddefenEmbrace())
            return;
        const auto program = mScripts.at(sXeddefenEmbraceScript);
        const auto victim = keyFor(target);
        auto& instance = instanceFor(*program, victim);
        if (!instance.mTimedEffect)
            instance.mLocals = ObScript::VirtualMachine::makeLocals(*program);
        instance.mTimedEffect = ESM4::RuntimeTimedScriptEffect{ sXeddefenEmbrace, double(effect.mDuration) };
    }

    bool OblivionScriptManager::dispatchVoiceOfSheogorath(
        const ESM::FormKey& source, const ESM4::SpellEffect& effect, const Ptr& target)
    {
        requireMutableRuntime();
        if (!mWorld.getScriptsEnabled() || target.isEmpty() || !target.getRefData().isEnabled()
            || !target.getClass().isActor() || target.getClass().getCreatureStats(target).isDead()
            || !supportsVoiceOfSheogorath())
            return false;
        const auto program = mScripts.at(sVoiceOfSheogorathScript);
        const auto actor = keyFor(target);
        auto& instance = instanceFor(*program, actor);
        if (instance.mTimedEffect)
        {
            instance.mTimedEffect->mRemainingSeconds = std::max(instance.mTimedEffect->mRemainingSeconds,
                double(effect.mDuration));
            return true;
        }
        instance.mLocals = ObScript::VirtualMachine::makeLocals(*program);
        instance.mTimedEffect = ESM4::RuntimeTimedScriptEffect{source, double(effect.mDuration)};
        execute(program, actor, actor, sScriptEffectStart, ESM::FormKey::dynamic("player", 1));
        return true;
    }

    void OblivionScriptManager::updateHerdirTorture(double secondsPassed)
    {
        const auto found = mScripts.find(sHerdirTortureScript);
        if (found == mScripts.end())
            return;
        if (const auto quest = mQuests.find(sLadyOfParanoia); quest != mQuests.end() && quest->second.mRunning
            && numericScriptValue(loadScriptLocal(sHerdirReference, "CastSpell")) == 1)
        {
            // The quest's location check runs before Herdir's object script.
            // Give it the new target before it can cancel a cast using the
            // previous witness's location.
            const auto target = loadScriptLocal(sHerdirReference, "TargetRef");
            if (keyFromValue(target))
                storeScriptLocal(sLadyOfParanoia, "HerdirTarget", target);
        }
        updateStartFinishEffect(sHerdirTortureScript, sHerdirReference, secondsPassed);
    }

    void OblivionScriptManager::updateStartFinishEffect(
        const ESM::FormKey& script, const ESM::FormKey& caster, double secondsPassed)
    {
        const auto found = mScripts.find(script);
        if (found == mScripts.end())
            return;
        const auto program = found->second;
        const auto unit = program->mUnit.serialize();
        for (auto it = mInstances.lower_bound(InstanceKey{ unit, {} }); it != mInstances.end() && it->first.mUnit == unit;)
        {
            auto& effect = it->second.mTimedEffect;
            if (effect)
                effect->mRemainingSeconds = std::max(0.0, effect->mRemainingSeconds - secondsPassed);
            if (!effect || effect->mRemainingSeconds > 0)
            {
                ++it;
                continue;
            }
            const auto victim = it->first.mContext;
            execute(program, victim, victim, sScriptEffectFinish, caster);
            it = mInstances.erase(it);
        }
    }

    void OblivionScriptManager::resumeObeliskActivations()
    {
        const auto quest = mQuests.find(sObeliskQuest);
        const auto program = mScripts.find(sObeliskScript);
        if (quest == mQuests.end() || !quest->second.mRunning || quest->second.mStage <= 0
            || program == mScripts.end())
            return;

        const auto unit = program->second->mUnit.serialize();
        for (auto it = mInstances.lower_bound({ unit, {} }); it != mInstances.end() && it->first.mUnit == unit; ++it)
        {
            const auto& ref = it->first.mContext;
            const auto* saved = referenceState(ref);
            if (!saved || saved->mDeleted || !saved->mEnabled
                || saved->mCustomState.contains(std::string(sObeliskOwnershipCleared)))
                continue;
            // The unsupported command stopped scripted activation after these
            // flags were set, before the script initialized the knight reserve.
            if (keyFromValue(loadScriptLocal(ref, "myActivator")) == sObeliskTurnOn
                && numericScriptValue(loadScriptLocal(ref, "Active")) == 1
                && numericScriptValue(loadScriptLocal(ref, "Deactivated")) == 0
                && numericScriptValue(loadScriptLocal(ref, "Respawn")) == 0
                && numericScriptValue(loadScriptLocal(ref, "RespawnCount")) == 0
                && numericScriptValue(loadScriptLocal(ref, "HeartCount")) == 0)
                dispatchObjectEvent(ref, "onactivate", sObeliskTurnOn);
        }
    }

    void OblivionScriptManager::resumeGatekeeperAssembly()
    {
        const auto quest = mQuests.find(sGatekeeperQuest);
        // Older saves ran Enable after all five grants were deferred. Only
        // repair an intact selection with no evidence of grants or removal.
        if (quest != mQuests.end() && quest->second.mStage >= 155)
        {
            const auto actor = keyFromValue(loadScriptLocal(sGatekeeperQuest, "rebuiltGatekeeperRef"));
            if (actor && *actor != sGatekeeperCistern
                && keyFromValue(loadScriptLocal(sGatekeeperCistern, "GatekeeperRef")) == actor
                && mWorld.getOblivionReferenceEnabled(*actor).value_or(false))
            {
                const auto* combat = mWorld.getOblivionCombatService();
                const auto* values = combat ? combat->findActorValues(*actor) : nullptr;
                const auto* life = combat ? combat->findActorLife(*actor) : nullptr;
                const auto* saved = mWorld.findOblivionSavedReference(*actor);
                if (!values || !values->mPassiveAbilities || !life || life->mPhase != ESM4::ActorLifePhase::Alive
                    || !saved || !mStore.search<ESM4::Creature>(values->mBase))
                    return;
                std::vector<ESM::FormKey> grants;
                for (const std::string part : { "Head", "Heart", "LeftArm", "Legs", "Torso" })
                {
                    const auto choice = numericScriptValue(loadScriptLocal(sGatekeeperQuest, "which" + part));
                    if (!choice || (*choice != 1 && *choice != 2 && !(part == "LeftArm" && *choice == 3)))
                        return;
                    const auto spell = mStore.findEsm4FormKey("SE09AbGK" + part + std::to_string(int(*choice)));
                    if (!spell || !mStore.search<ESM4::Spell>(*spell) || isActorSpellRemoved(*actor, *spell)
                        || saved->mCustomState.contains(std::string(OblivionHealthAbilityPrefix) + spell->serialize())
                        || std::ranges::find(*values->mPassiveAbilities, *spell, &ESM4::RuntimePassiveAbility::mSpell)
                            != values->mPassiveAbilities->end())
                        return;
                    grants.push_back(*spell);
                }
                for (const auto& spell : grants)
                    call("AddSpell", ObScript::ReferenceValue{ *actor, {} },
                        { ObScript::ReferenceValue{ spell, {} } }, {}, {});
                return;
            }
        }

        if (quest == mQuests.end() || !quest->second.mRunning || quest->second.mStage != 155
            || numericScriptValue(loadScriptLocal(sGatekeeperCistern, "createGatekeeper")) != 2
            || keyFromValue(loadScriptLocal(sGatekeeperCistern, "GatekeeperRef")) != sGatekeeperCistern
            || keyFromValue(loadScriptLocal(sGatekeeperQuest, "rebuiltGatekeeperRef")) != sGatekeeperCistern)
            return;

        // Earlier explicit GetSelf calls stored the Cistern in both aliases.
        // Let the altar script repeat its selection with the saved body parts.
        if (storeScriptLocal(sGatekeeperCistern, "createGatekeeper", std::int64_t(1)))
            trace("resume Gatekeeper assembly after stale Cistern aliases");
    }

    void OblivionScriptManager::updateMazaddhaAppointment()
    {
        const auto quest = mQuests.find(sLadyOfParanoia);
        if (quest == mQuests.end() || !quest->second.mRunning
            || !std::ranges::binary_search(quest->second.mCompletedStages, 80)
            || std::ranges::binary_search(quest->second.mCompletedStages, 100))
            return;

        // Herdir can obtain Nelrene's confession (110) before the player has
        // collected the proof (100). The appointment is still pending.
        static const auto mazaddha = ESM::FormKey::content("oblivion.esm", 0x01586b);
        const auto agreementDay = loadScriptLocal(sLadyOfParanoia, "DayCheck");
        if (mWorld.getOblivionReferenceEnabled(mazaddha, referenceQueryIndex()).value_or(false))
        {
            const auto actor = ptrFor(mazaddha);
            // His object script performs the handoff when he is indoors and
            // away from the player. His house may never enter the active scene.
            if (!actor.isEmpty() && actor.isInCell() && !actor.getCell()->isExterior()
                && !mWorld.mWorldScene->isCellActive(*actor.getCell()))
            {
                dispatchObjectEvent(actor, "gamemode");
                if (!actor.getRefData().isEnabled())
                {
                    // A long Wait can cross midnight before this script runs.
                    // Keep the day he made the promise (or the due date in an old save).
                    storeScriptLocal(sLadyOfParanoia, "DayCheck", agreementDay);
                }
            }
            return;
        }

        if (numericScriptValue(agreementDay) >= mWorld.getGlobalInt(Globals::sDaysPassed)
            || numericScriptValue(loadScriptLocal(sLadyOfParanoia, "MazaddhaClear")) == 0
            || numericScriptValue(loadScriptLocal(sLadyOfParanoia, "MazaddhaDead")) == 0)
            return;

        // The quest unlocks the interior reference; package door policy can
        // leave either half locked, including in saves made after that result.
        static const std::array doors{ ESM::FormKey::content("oblivion.esm", 0x0124e3),
            ESM::FormKey::content("oblivion.esm", 0x012c9d) };
        for (const auto& key : doors)
        {
            const auto door = ptrFor(key);
            if (door.isEmpty() || door.getType() != ESM::REC_DOOR4 || !door.getCellRef().isLocked())
                continue;
            door.getCellRef().unlock();
            if (auto* saved = referenceState(key))
            {
                saved->mLockLevel = door.getCellRef().getLockLevel();
                saved->mCustomState["locked"] = false;
            }
            trace("mazaddha-appointment-unlock ref=" + key.serialize());
        }
    }

    bool OblivionScriptManager::supportsInstantWeaponEffect(const ESM::FormKey& script) const
    {
        const auto found = mScripts.find(script);
        if (found == mScripts.end()) return false;
        const auto& program = *found->second;
        return program.mUnit.mContext == ObScript::ExecutionContext::Effect && !program.mEntryPoints.empty()
            && std::ranges::all_of(program.mEntryPoints, [](const ObScript::EntryPoint& entry) {
                   return entry.mRuntimeArguments.empty()
                       && (Misc::StringUtils::ciEqual(entry.mEvent, sScriptEffectStart)
                           || Misc::StringUtils::ciEqual(entry.mEvent, sScriptEffectUpdate));
               });
    }

    void OblivionScriptManager::dispatchInstantWeaponEffect(
        const ESM::FormKey& script, const Ptr& target, const Ptr& caster)
    {
        requireMutableRuntime();
        if (!mWorld.getScriptsEnabled() || target.isEmpty() || !supportsInstantWeaponEffect(script))
            return;
        const auto program = mScripts.at(script);
        auto locals = ObScript::VirtualMachine::makeLocals(*program);
        const auto victim = keyFor(target);
        const auto source = keyFor(caster);
        // A zero-duration contact still updates once. Dawnfang's update
        // must see the victim's life state from the committed weapon hit.
        execute(program, victim, victim, sScriptEffectStart, source, {}, &locals);
        execute(program, victim, victim, sScriptEffectUpdate, source, {}, &locals);
        trace("instant weapon effect: script=" + script.serialize() + " target=" + victim.serialize());
    }

    static bool isStartOnlyEffect(const ObScript::Program& program)
    {
        return program.mUnit.mContext == ObScript::ExecutionContext::Effect && !program.mEntryPoints.empty()
            && std::ranges::all_of(program.mEntryPoints, [](const ObScript::EntryPoint& entry) {
                   return Misc::StringUtils::ciEqual(entry.mEvent, sScriptEffectStart) && entry.mRuntimeArguments.empty();
               });
    }

    bool OblivionScriptManager::supportsScriptedWeaponPoison(const ESM4::Potion& potion) const
    {
        const auto script = ESM4::scriptedWeaponPoisonEffect(potion);
        if (!script)
            return false;
        const auto found = mScripts.find(*script);
        return found != mScripts.end() && isStartOnlyEffect(*found->second);
    }

    bool OblivionScriptManager::isActorSpellRemoved(const ESM::FormKey& actor, const ESM::FormKey& spell) const
    {
        const auto* state = mWorld.findOblivionSavedReference(actor);
        return state && state->mCustomState.contains(oblivionRemovedSpellKey(spell));
    }

    void OblivionScriptManager::dispatchScriptedWeaponPoison(
        const ESM::FormKey& poison, const Ptr& target, const Ptr& caster)
    {
        requireMutableRuntime();
        const auto* potion = mStore.search<ESM4::Potion>(poison);
        if (!mWorld.getScriptsEnabled() || !potion || !supportsScriptedWeaponPoison(*potion)
            || target.isEmpty() || target.getClass().getCreatureStats(target).isDead())
            return;
        const auto* combat = mWorld.getOblivionCombatService();
        if (!combat || (target == mWorld.getPlayerPtr() ? combat->getPlayerValue(67)
                                                        : combat->getNonPlayerValue(target, 67)) >= 100.f)
            return;
        const auto program = mScripts.at(*ESM4::scriptedWeaponPoisonEffect(*potion));
        auto locals = ObScript::VirtualMachine::makeLocals(*program);
        const auto victim = keyFor(target);
        execute(program, victim, victim, sScriptEffectStart, keyFor(caster), {}, &locals);
        trace("weapon poison spell effect: poison=" + poison.serialize() + " target=" + victim.serialize());
    }

    bool OblivionScriptManager::consumeInstantScriptedPotion(
        const Ptr& item, const Ptr& actor, const ESM4::Potion& potion)
    {
        if (!potion.mScriptId.isZeroOrUnset() || potion.mEffects.size() != 1)
            return false;
        return consumeInstantScriptEffect(item, actor, potion.mEffects.front(), 0);
    }

    bool OblivionScriptManager::consumeInstantScriptedIngredient(
        const Ptr& item, const Ptr& actor, const ESM4::Ingredient& ingredient)
    {
        const auto key = mStore.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key || *key != ESM::FormKey::content("Oblivion.esm", 0x13186)
            || (ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || (ingredient.mEnchantment.flags & 0xff) != 3 || ingredient.mEffects.size() != 1)
            return false;
        if (const auto* winner = mStore.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR))
            return false;
        const auto& effect = ingredient.mEffects.front();
        if (!effect.mScriptEffect || effect.mActorValue != 8
            || effect.mScriptEffect->mScript != ESM::FormKey::content("Oblivion.esm", 0x13185))
            return false;
        return consumeInstantScriptEffect(item, actor, effect, ESM::fourCC("FOAT"));
    }

    bool OblivionScriptManager::consumeInstantScriptEffect(
        const Ptr& item, const Ptr& actor, const ESM4::SpellEffect& effect, std::uint32_t visual)
    {
        requireMutableRuntime();
        if (actor != mWorld.getPlayerPtr() || actor.getClass().getCreatureStats(actor).isDead()
            || !mWorld.getScriptsEnabled() || !item.getCellRef().getNativeScriptOwner().isNull())
            return false;
        if (effect.mId != ESM::fourCC("SEFF") || !effect.mScriptEffect || effect.mDuration || effect.mRange
            || effect.mArea || effect.mMagnitude || effect.mScriptEffect->mVisualEffect.value_or(0) != visual
            || effect.mScriptEffect->mFlags.value_or(0))
            return false;
        const auto found = mScripts.find(effect.mScriptEffect->mScript);
        if (found == mScripts.end())
            return false;
        const auto program = found->second;
        if (!isStartOnlyEffect(*program))
            return false;

        // The dose is instantaneous. Each use gets fresh locals and leaves no active effect to restore.
        auto locals = ObScript::VirtualMachine::makeLocals(*program);
        auto debit = actor.getClass().getInventoryStore(actor).prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid())
            return false;
        mWorld.getWorldModel().registerPtr(item);
        if (!debit->commit())
            throw std::logic_error("native scripted consumable debit changed during publication");
        const auto player = keyFor(actor);
        execute(program, player, player, sScriptEffectStart, player, {}, &locals);
        trace("consumed instant scripted effect: script=" + effect.mScriptEffect->mScript.serialize());
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notify();
        return true;
    }

    std::optional<ESM::FormKey> OblivionScriptManager::keyFromValue(const ObScript::Value& value) const
    {
        if (const auto* reference = std::get_if<ObScript::ReferenceValue>(&value))
        {
            if (!reference->mKey.isNull())
                return reference->mKey;
            if (const auto key = mStore.findEsm4FormKey(reference->mName))
                return key;
        }
        if (const auto* name = std::get_if<std::string>(&value))
        {
            if (name->starts_with("content:") || name->starts_with("dynamic:"))
                return ESM::FormKey::deserialize(*name);
            return mStore.findEsm4FormKey(*name);
        }
        return std::nullopt;
    }

    ESM::FormKey OblivionScriptManager::keyArgument(const std::optional<ObScript::Value>& target,
        const std::vector<ObScript::Value>& arguments, std::size_t argument,
        const ObScript::RuntimeContext& context) const
    {
        if (target)
            if (const auto key = keyFromValue(*target))
                return *key;
        if (argument < arguments.size())
            if (const auto key = keyFromValue(arguments[argument]))
                return *key;
        return context.mSelf;
    }

    ESM4::RuntimeReferenceState* OblivionScriptManager::referenceState(const ESM::FormKey& key)
    {
        if (!mWorld.mOblivionRuntimeState)
            mWorld.mOblivionRuntimeState
                = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
        auto& references = mWorld.mOblivionRuntimeState->mReferences;
        if (const auto* index = referenceQueryIndex())
        {
            if (const auto* found = index->find(key))
                return const_cast<ESM4::RuntimeReferenceState*>(found);
        }
        else if (auto* found = mWorld.findOblivionSavedReference(key)) return found;

        ESM4::RuntimeReferenceState state;
        if (key.isDynamic())
        {
            // A new factory reference has no static FormKeyIndex entry. Use
            // the same live projection as saves/pickup, importing only this
            // reference so unrelated cached script state remains authoritative.
            // Private preparations and unavailable keys cannot create state.
            if (mWorld.mWorldModel.getDynamicNativePtr(key).isEmpty())
                return nullptr;
            auto live = mWorld.captureOblivionRuntimeState();
            const auto current = std::find_if(live.mReferences.begin(), live.mReferences.end(),
                [&](const ESM4::RuntimeReferenceState& value) { return value.mKey == key; });
            if (current == live.mReferences.end())
                return nullptr;
            state = std::move(*current);
        }
        else
        {
            const ESM::FormRecordMetadata* metadata = mStore.getFormKeyIndex().resolve(key);
            const auto base = mReferenceBases.find(key);
            if (metadata == nullptr || !metadata->mParent || base == mReferenceBases.end())
                return nullptr;

            state.mKey = key;
            state.mBase = base->second;
            state.mCell = *metadata->mParent;
            // An off-cell script can publish reference state before the first
            // live container capture. Seed stock before that state can own it.
            if (const auto* container = mStore.search<ESM4::Container>(state.mBase))
                state.mInventory = OblivionProfileServices::authoredInventory(
                    mStore, mResolver, container->mInventory, false);
            const auto* placed = mStore.search<ESM4::Reference>(key);
            const bool marker = placed && placed->mIsMapMarker;
            if (marker || (placed && mStore.get<ESM4::LevelledCreature>().search(placed->mBaseObj)))
            {
                // These placements may have no live reference while a script
                // changes their state from another cell.
                state.mPosition = placed->mPos;
                state.mEnabled = !(placed->mFlags & ESM4::Rec_Disabled);
                state.mDeleted = (placed->mFlags & ESM4::Rec_Deleted) != 0;
            }
            if (const Ptr ptr = marker ? mWorld.mWorldModel.getPtr(placed->mId) : ptrFor(key); !ptr.isEmpty())
            {
                state.mEnabled = ptr.getRefData().isEnabled();
                state.mDeleted = ptr.mRef->isDeleted();
                state.mPosition = ptr.getRefData().getPosition();
                // Publish a complete actor inventory, before the reference can
                // be mistaken for an authoritative saved empty inventory by
                // lazy class construction. Existing saved empties stay intact.
                if (ptr.getType() == ESM::REC_NPC_4 || ptr.getType() == ESM::REC_CREA4)
                    state.mInventory = mWorld.captureOblivionInventory(ptr);
                else if (ptr.getType() == ESM::REC_CONT4 && ptr.getRefData().getCustomData())
                    state.mInventory = mWorld.captureOblivionInventory(ptr);
                try
                {
                    state.mLockLevel = ptr.getCellRef().getLockLevel();
                }
                catch (const std::logic_error&)
                {
                }
            }
        }
        references.push_back(std::move(state));
        std::sort(references.begin(), references.end(), [](const auto& left, const auto& right) {
            return left.mKey < right.mKey;
        });
        const auto found = std::lower_bound(references.begin(), references.end(), key,
            [](const ESM4::RuntimeReferenceState& value, const ESM::FormKey& wanted) {
                return value.mKey < wanted;
            });
        return found != references.end() && found->mKey == key ? &*found : nullptr;
    }

    void OblivionScriptManager::persistAnimationState(const ESM::FormKey& reference,
        std::string_view group, int mode, bool playing, bool scripted)
    {
        requireMutableRuntime();
        if (ESM4::RuntimeReferenceState* state = referenceState(reference))
        {
            state->mCustomState["obscript.animation_group"] = std::string(group);
            state->mCustomState["obscript.animation_mode"] = std::int64_t(mode);
            state->mCustomState["obscript.animation_playing"] = playing;
            state->mCustomState["obscript.animation_scripted"] = scripted;
            if (playing)
            {
                state->mCustomState.erase(SelectedIdleGroup);
                state->mCustomState["obscript.animation_progress"] = 0.0;
                state->mCustomState["obscript.animation_loop_count"] = std::int64_t(0);
                state->mCustomState["obscript.animation_absolute"] = false;
            }
        }
    }

    namespace
    {
        constexpr std::string_view ShaderAge = "obscript.shader.age.";
        constexpr std::string_view ShaderDuration = "obscript.shader.duration.";

        constexpr std::string_view ModelEffectDuration = "obscript.effect-model.duration.";
        constexpr std::string_view ModelEffectId = "tes4-script-model:";

        bool hasEffectVisual(const std::string& name)
        {
            return name.starts_with(ShaderAge) || name.starts_with(ModelEffectDuration);
        }

        void clearEffectVisuals(MWRender::Animation& animation)
        {
            if (auto* model = animation.getObjectRoot())
                MWRender::clearOblivionParticleShaders(*model);
            std::vector<std::string> toRemove;
            for (const auto effect : animation.getLoopingEffects())
                if (effect.starts_with(ModelEffectId))
                    toRemove.emplace_back(effect);
            for (const auto& effect : toRemove)
                animation.removeEffect(effect);
        }

        Ptr liveEffectVisualOwner(World& world, const ESM::FormKeyResolver& resolver, const ESM::FormKey& key)
        {
            if (key == ESM::FormKey::dynamic("player", 1)) return world.getPlayerPtr();
            if (key.isDynamic()) return world.getWorldModel().getDynamicNativePtr(key);
            const auto id = resolver.toFormId(key);
            // A visual/timer update must not materialize inactive saved cells.
            return id ? world.getWorldModel().getPtr(*id) : Ptr{};
        }

        // Validate visual timers and their winning effect records before
        // publishing a save replacement.
        void validateEffectVisualState(const ESM4::RuntimeReferenceState& state, const ESMStore& store)
        {
            resolveOblivionReferenceVisualAbility(store, state);
            for (const auto& [name, value] : state.mCustomState)
            {
                if (name.starts_with(ModelEffectDuration))
                {
                    const auto suffix = std::string_view(name).substr(ModelEffectDuration.size());
                    const auto key = ESM::FormKey::deserialize(suffix);
                    const auto* record = store.search<ESM4::EffectSetting>(key);
                    const auto* remaining = std::get_if<double>(&value);
                    if (key.serialize() != suffix || !record || oblivionMagicEffectModel(*record).empty()
                        || !remaining || !std::isfinite(*remaining) || (*remaining < 0 && *remaining != -1))
                        throw std::invalid_argument("Invalid saved TES4 magic effect model state: " + name);
                    continue;
                }
                const bool age = name.starts_with(ShaderAge);
                if (!age && !name.starts_with(ShaderDuration)) continue;
                const auto suffix = std::string_view(name).substr(age ? ShaderAge.size() : ShaderDuration.size());
                const auto key = ESM::FormKey::deserialize(suffix);
                const auto* record = store.search<ESM4::EffectShader>(key);
                const auto* number = std::get_if<double>(&value);
                if (key.serialize() != suffix || !record || !number || !std::isfinite(*number)
                    || (age ? *number < 0 : (*number < 0 && *number != -1)))
                    throw std::invalid_argument("Invalid saved TES4 effect shader state: " + name);
                MWRender::validateOblivionParticleShader(*record);
                if (!state.mCustomState.contains(std::string(age ? ShaderDuration : ShaderAge) + std::string(suffix)))
                    throw std::invalid_argument("Unpaired saved TES4 effect shader state: " + name);
            }
        }
    }

    void OblivionScriptManager::updateEffectVisuals(double seconds)
    {
        if (mEffectVisualSceneReset && mWorld.mRendering && mWorld.mWorldScene)
        {
            // A direct/in-process restore may reuse an existing model. Clear
            // discarded visual instances once, outside the no-throw restore
            // commit, before reconstructing the incoming reference state.
            for (CellStore* cell : mWorld.mWorldScene->getActiveCells())
                cell->forEach([&](const Ptr& ptr) {
                    if (auto* animation = mWorld.mRendering->getAnimation(ptr))
                        clearEffectVisuals(*animation);
                    return true;
                });
            if (const Ptr player = mWorld.getPlayerPtr(); !player.isEmpty())
                if (auto* animation = mWorld.mRendering->getAnimation(player))
                    clearEffectVisuals(*animation);
            mEffectVisualSceneReset = false;
        }
        for (auto owner = mEffectVisualOwners.begin(); owner != mEffectVisualOwners.end();)
        {
            const bool player = *owner == ESM::FormKey::dynamic("player", 1);
            auto* state = player ? nullptr : referenceState(*owner);
            if (!player && !state)
            {
                owner = mEffectVisualOwners.erase(owner);
                continue;
            }
            auto& visuals = player ? mPlayerModelVisuals : state->mCustomState;
            const Ptr ptr = liveEffectVisualOwner(mWorld, mResolver, *owner);
            auto* animation = ptr.isEmpty() || !mWorld.mRendering
                ? nullptr : mWorld.mRendering->getAnimation(ptr);
            auto* model = animation ? animation->getObjectRoot() : nullptr;
            bool active = false;
            for (auto entry = visuals.begin(); entry != visuals.end();)
            {
                if (entry->first.starts_with(ModelEffectDuration))
                {
                    const auto suffix = std::string_view(entry->first).substr(ModelEffectDuration.size());
                    const auto& record = *mStore.search<ESM4::EffectSetting>(ESM::FormKey::deserialize(suffix));
                    const auto path = oblivionMagicEffectModel(record);
                    const auto id = std::string(ModelEffectId) + path.value();
                    double& remaining = std::get<double>(entry->second);
                    if (remaining >= 0)
                        remaining = std::max(0.0, remaining - seconds);
                    if (remaining == 0 || (state && state->mDeleted))
                    {
                        if (animation)
                            animation->removeEffect(id);
                        entry = visuals.erase(entry);
                        continue;
                    }
                    if (animation)
                    {
                        if (!ptr.getRefData().isEnabled())
                            animation->removeEffect(id);
                        else if (mWorld.mRendering->getResourceSystem()->getVFS()->exists(path))
                            animation->addEffect(path.value(), id, true, {}, {}, false, false);
                    }
                    active = true;
                    ++entry;
                    continue;
                }
                if (!entry->first.starts_with(ShaderAge)) { ++entry; continue; }
                const auto suffix = entry->first.substr(ShaderAge.size());
                auto duration = visuals.find(std::string(ShaderDuration) + suffix);
                double& remaining = std::get<double>(duration->second);
                if (remaining >= 0) remaining = std::max(0.0, remaining - seconds);
                if (remaining == 0)
                {
                    if (model) MWRender::removeOblivionParticleShader(*model, suffix);
                    visuals.erase(duration);
                    entry = visuals.erase(entry);
                    continue;
                }
                double& elapsed = std::get<double>(entry->second);
                elapsed += seconds;
                if (model && ptr.getRefData().isEnabled() && !ptr.mRef->isDeleted())
                    MWRender::advanceOblivionParticleShader(*model, suffix,
                        *mStore.search<ESM4::EffectShader>(ESM::FormKey::deserialize(suffix)),
                        *mWorld.mRendering->getResourceSystem(), elapsed, seconds);
                else if (model) MWRender::removeOblivionParticleShader(*model, suffix);
                active = true;
                ++entry;
            }
            if (active) ++owner;
            else owner = mEffectVisualOwners.erase(owner);
        }
        if (!mShaderReportPath.empty())
        {
            const std::filesystem::path temporary = mShaderReportPath.string() + ".tmp";
            {
                std::ofstream out(temporary);
                out << "{\"effect_shaders\":[";
                writeEffectShaderReport(out);
                out << "]}";
            }
            std::error_code error;
            std::filesystem::rename(temporary, mShaderReportPath, error);
        }
    }

    const MWMechanics::OblivionSavedReferenceIndex* OblivionScriptManager::referenceQueryIndex() const
    {
        if (!mReferenceQueries || !mReferenceQueries->mIndex)
            return nullptr;
        if (mWorld.mOblivionRuntimeState
            && mReferenceQueries->mIndex->matches(mWorld.mOblivionRuntimeState->mReferences))
            return &*mReferenceQueries->mIndex;
        mReferenceQueries->mIndex.reset();
        return nullptr;
    }

    const ESM4::RuntimeReferenceState* OblivionScriptManager::referenceState(const ESM::FormKey& key) const
    {
        if (const auto* index = referenceQueryIndex())
            return index->find(key);
        return mWorld.findOblivionSavedReference(key);
    }

    void OblivionScriptManager::activateFromScript(const ESM::FormKey& key, const Ptr& target, const Ptr& activator)
    {
        const bool inserted = mSuppressedActivations.insert(key).second;
        try
        {
            if (auto action = target.getClass().activate(target, activator))
                action->execute(activator, true);
        }
        catch (...)
        {
            if (inserted) mSuppressedActivations.erase(key);
            throw;
        }
        if (inserted) mSuppressedActivations.erase(key);
    }

    bool OblivionScriptManager::hasNoRumors(const ESM::FormKey& actor) const
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto base = mWorld.getOblivionReferenceBaseKey(key);
        if (!base) return false;
        const auto* npc = mStore.search<ESM4::Npc>(*base);
        if (!npc) return mStore.search<ESM4::Creature>(*base) != nullptr;
        if (key == ESM::FormKey::dynamic("player", 1))
        {
            if (mWorld.mOblivionRuntimeState)
            {
                const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
                if (auto it = values.find(NoRumorsKey); it != values.end()) return it->second != 0;
            }
        }
        else if (const auto* state = referenceState(key))
        {
            if (auto it = state->mCustomState.find(NoRumorsKey); it != state->mCustomState.end())
                return it->second == ESM4::RuntimeValue(true);
        }
        return (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_NoRumors) != 0;
    }

    bool OblivionScriptManager::isUnconscious(const ESM::FormKey& actor) const
    {
        return actorFlag(actor, "obscript.unconscious");
    }

    bool OblivionScriptManager::isGhost(const ESM::FormKey& actor) const
    {
        return actorFlag(actor, "obscript.ghost");
    }

    bool OblivionScriptManager::isActorAiDisabled(const ESM::FormKey& actor) const
    {
        return actorFlag(actor, ActorAiDisabledKey);
    }

    float OblivionScriptManager::scriptedActorAlpha(const ESM::FormKey& actor) const
    {
        if (actor == ESM::FormKey::dynamic("player", 1))
        {
            if (mWorld.mOblivionRuntimeState)
            {
                const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
                if (const auto found = values.find(ActorAlphaKey); found != values.end())
                    return static_cast<float>(std::clamp(found->second, 0., 1.));
            }
        }
        else if (const auto* state = referenceState(actor))
        {
            if (const auto found = state->mCustomState.find(ActorAlphaKey); found != state->mCustomState.end())
                if (const auto* alpha = std::get_if<double>(&found->second))
                    return static_cast<float>(std::clamp(*alpha, 0., 1.));
        }
        return 1.f;
    }

    void OblivionScriptManager::restoreSheogorathAfterAccession()
    {
        static const auto retakingFringe = ESM::FormKey::content("oblivion.esm", 0x0135b4);
        const auto* quest = findQuestState(retakingFringe);
        if (!quest || !std::ranges::binary_search(quest->mCompletedStages, 10))
            return;

        static const auto sheogorath = ESM::FormKey::content("oblivion.esm", 0x013641);
        static const auto palace = ESM::FormKey::content("oblivion.esm", 0x012f55);
        auto* actor = mWorld.findOblivionSavedReference(sheogorath);
        // SE08 stage 10 re-enables Sheogorath after the accession fade and move.
        // An older save can retain the old opacity through that transition.
        if (actor && actor->mEnabled && !actor->mDeleted && actor->mCell == palace
            && scriptedActorAlpha(sheogorath) == 0.f
            && loadScriptLocal(sheogorath, "SE07SheoMove") == ObScript::Value(std::int64_t(4))
            && loadScriptLocal(sheogorath, "SE11SheogorathVanish") == ObScript::Value(std::int64_t(0)))
        {
            actor->mCustomState.erase(ActorAlphaKey);
            trace("restored Sheogorath opacity after accession");
        }
    }

    bool OblivionScriptManager::actorFlag(const ESM::FormKey& actor, const char* flag) const
    {
        if (!mWorld.mOblivionRuntimeState) return false;
        if (actor == ESM::FormKey::dynamic("player", 1))
        {
            const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
            const auto found = values.find(flag);
            return found != values.end() && found->second != 0;
        }
        const auto* state = referenceState(actor);
        if (!state) return false;
        const auto found = state->mCustomState.find(flag);
        return found != state->mCustomState.end() && found->second == ESM4::RuntimeValue(true);
    }

    ObScript::Value OblivionScriptManager::resolveName(
        std::string_view name, const ObScript::RuntimeContext& context)
    {
        requireMutableRuntime();
        if (const auto key = ObScript::builtinReferenceKey(name, context.mSelf, context.mActionReference))
            return ObScript::ReferenceValue{ *key, lower(name) };
        if (const auto key = mStore.findEsm4FormKey(name))
        {
            if (const auto* global = mStore.search<ESM4::GlobalVariable>(*key);
                global && (Misc::StringUtils::ciEqual(global->mEditorId, "GameDaysPassed")
                    || Misc::StringUtils::ciEqual(global->mEditorId, "GameHour")
                    || Misc::StringUtils::ciEqual(global->mEditorId, "GameDay")
                    || Misc::StringUtils::ciEqual(global->mEditorId, "GameMonth")
                    || Misc::StringUtils::ciEqual(global->mEditorId, "GameYear")
                    || Misc::StringUtils::ciEqual(global->mEditorId, "TimeScale")))
            {
                // Calendar globals project the live clock owner. The runtime
                // snapshot can predate ordinary time advance or a Wait jump.
                const GlobalVariableName calendarName(global->mEditorId);
                // GameHour is declared short in Oblivion.esm, but the native
                // expression reader loads the clock's fractional float directly.
                if (Misc::StringUtils::ciEqual(global->mEditorId, "GameHour"))
                    return double(mWorld.getTimeStamp().getHour());
                if (global->mType == 'f')
                    return double(mWorld.getGlobalFloat(calendarName));
                return std::int64_t(mWorld.getGlobalInt(calendarName));
            }
            if (mWorld.mOblivionRuntimeState)
            {
                const auto global = mWorld.mOblivionRuntimeState->mGlobals.find(*key);
                if (global != mWorld.mOblivionRuntimeState->mGlobals.end())
                    return std::visit([](const auto& value) -> ObScript::Value { return value; }, global->second);
            }
            return ObScript::ReferenceValue{ *key, std::string(name) };
        }
        return ObScript::ReferenceValue{ {}, std::string(name) };
    }

    ObScript::Value OblivionScriptManager::loadScriptLocal(const ESM::FormKey& target, std::string_view name)
    {
        requireMutableRuntime();
        std::shared_ptr<const ObScript::Program> program;
        ESM::FormKey instance = target;
        if (const auto quest = mQuestScripts.find(target); quest != mQuestScripts.end())
        {
            const auto found = mScripts.find(quest->second);
            if (found != mScripts.end())
                program = found->second;
        }
        else
        {
            program = scriptFor(target);
        }
        if (!program)
            return std::monostate{};
        Instance& state = instanceFor(*program, instance);
        for (std::size_t i = 0; i < program->mLocals.size(); ++i)
            if (Misc::StringUtils::ciEqual(program->mLocals[i].mName, name))
                return state.mLocals[i];
        return std::monostate{};
    }

    bool OblivionScriptManager::storeScriptLocal(
        const ESM::FormKey& target, std::string_view name, const ObScript::Value& value)
    {
        requireMutableRuntime();
        std::shared_ptr<const ObScript::Program> program;
        if (const auto quest = mQuestScripts.find(target); quest != mQuestScripts.end())
        {
            const auto found = mScripts.find(quest->second);
            if (found != mScripts.end())
                program = found->second;
        }
        else
        {
            program = scriptFor(target);
        }
        if (!program)
            return false;
        Instance& state = instanceFor(*program, target);
        for (std::size_t i = 0; i < program->mLocals.size(); ++i)
        {
            if (!Misc::StringUtils::ciEqual(program->mLocals[i].mName, name))
                continue;
            ObScript::ValueType type = ObScript::ValueType::Long;
            switch (program->mLocals[i].mType)
            {
                case ObScript::VariableType::Short: type = ObScript::ValueType::Short; break;
                case ObScript::VariableType::Integer: type = ObScript::ValueType::Integer; break;
                case ObScript::VariableType::Long: type = ObScript::ValueType::Long; break;
                case ObScript::VariableType::Float: type = ObScript::ValueType::Float; break;
                case ObScript::VariableType::Reference: type = ObScript::ValueType::Reference; break;
            }
            state.mLocals[i] = ObScript::convert(value, type);
            return true;
        }
        return false;
    }

    ObScript::Value OblivionScriptManager::loadMember(
        const ObScript::Value& target, std::string_view name, const ObScript::RuntimeContext&)
    {
        requireMutableRuntime();
        const auto key = keyFromValue(target);
        return key ? loadScriptLocal(*key, name) : ObScript::Value(std::monostate{});
    }

    void OblivionScriptManager::storeExternal(
        std::string_view name, const ObScript::Value& value, const ObScript::RuntimeContext&)
    {
        requireMutableRuntime();
        const auto key = mStore.findEsm4FormKey(name);
        if (!key)
            throw ObScript::RuntimeError("OBSV101", "Unknown external variable " + std::string(name));
        if (!mWorld.mOblivionRuntimeState)
            mWorld.mOblivionRuntimeState
                = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
        ESM4::RuntimeValue saved;
        if (const auto* number = std::get_if<double>(&value))
            saved = *number;
        else if (const auto* text = std::get_if<std::string>(&value))
            saved = *text;
        else
            saved = ObScript::asInteger(value);
        mWorld.mOblivionRuntimeState->mGlobals[*key] = saved;
        const ESM::Variant& global = mWorld.mGlobalVariables[GlobalVariableName(name)];
        if (global.getType() == ESM::VT_Float)
            mWorld.setGlobalFloat(GlobalVariableName(name), static_cast<float>(ObScript::asNumber(value)));
        else if (global.getType() == ESM::VT_String)
            mWorld.mGlobalVariables[GlobalVariableName(name)].setString(ObScript::valueString(value));
        else
            mWorld.setGlobalInt(GlobalVariableName(name), static_cast<int>(ObScript::asInteger(value)));
    }

    void OblivionScriptManager::storeMember(const ObScript::Value& target, std::string_view name,
        const ObScript::Value& value, const ObScript::RuntimeContext&)
    {
        requireMutableRuntime();
        const auto key = keyFromValue(target);
        if (!key || !storeScriptLocal(*key, name, value))
            throw ObScript::RuntimeError("OBSV102", "Unknown member variable " + std::string(name));
    }

    ObScript::Value OblivionScriptManager::call(std::string_view command,
        const std::optional<ObScript::Value>& target, const std::vector<ObScript::Value>& arguments,
        const ObScript::RuntimeContext& context, const ObScript::SourceLocation&)
    {
        requireMutableRuntime();
        const std::string name = lower(command);
        ++mCommandCounts[name];
        if (target && !keyFromValue(*target))
        {
            // The original PlayGroup uses the script owner when its reference
            // variable is unset, as on the Vahtacen pillar.
            const auto* reference = std::get_if<ObScript::ReferenceValue>(&*target);
            if (name != "playgroup" || !reference || !reference->mName.empty())
                return std::int64_t(0);
        }
        const auto argument = [&](std::size_t index) -> ObScript::Value {
            return index < arguments.size() ? arguments[index] : ObScript::Value(std::monostate{});
        };
        const auto subjectKey = [&](std::size_t index = 0) { return keyArgument(target, arguments, index, context); };
        const auto objectKey = [&]() {
            if (target)
                if (const auto key = keyFromValue(*target))
                    return *key;
            return context.mSelf;
        };
        const auto objectPtr = [&]() { return ptrFor(objectKey()); };
        const auto messageBoxOwner = [&]() {
            const auto self = ESM4::runtimeReferenceKey(objectKey());
            if (self == ESM::FormKey::dynamic("player", 1)) return self;
            // Original5072B0 uses a permanent reference's FormID, otherwise
            // the executing script's FormID. Other pollers must not consume it.
            if (const auto* reference = mStore.search<ESM4::Reference>(self))
            {
                if (!(reference->mFlags & 0x4000u)) return self;
            }
            else if (const auto* actor = mStore.search<ESM4::ActorCharacter>(self))
            {
                if (!(actor->mFlags & 0x4000u)) return self;
            }
            const auto script = context.mUnit.mOwner;
            if (const auto quest = mQuestScripts.find(script); quest != mQuestScripts.end())
                return quest->second;
            return script;
        };
        const auto isDispositionActor = [&](const ESM::FormKey& key) {
            const auto base = mWorld.getOblivionReferenceBaseKey(key);
            return base && (mStore.search<ESM4::Npc>(*base) || mStore.search<ESM4::Creature>(*base));
        };
        const auto ensureScriptActorValues = [&](const ESM::FormKey& requested) {
            const auto key = ESM4::runtimeReferenceKey(requested);
            const auto* combat = mWorld.getOblivionCombatService();
            if (!combat || combat->findActorValues(key)) return;
            // An explicit script reference may name a cold actor. Resolve its
            // object and run the shared native constructor before reading or
            // changing current values; this does not activate its scene/process.
            const Ptr ptr = ptrFor(key);
            if (ptr.isEmpty()) return;
            if (key == ESM::FormKey::dynamic("player", 1))
                mWorld.initializeOblivionPlayerActor();
            else
                mWorld.initializeOblivionNonPlayerActor(ptr, ESM4::ActorValueProcess::Low);
        };
        const auto oblivionAi = [&]() { return mWorld.getOblivionAiService(); };
        const auto playAnimation = [&](const Ptr& ptr, const std::string& group, int mode, bool scripted = true) {
            bool played = false;
            if (!ptr.isEmpty() && scripted && (ptr.getType() == ESM::REC_ACTI4 || ptr.getType() == ESM::REC_STAT4)
                && ptr.isInCell()
                && mWorld.mWorldScene && !mWorld.getWorldScene().isCellActive(*ptr.getCell()))
            {
                // A linked switch can animate scenery in another cell. The object's
                // controller picks up its saved animation when that cell becomes active.
                if (auto pending = pendingOblivionSceneryAnimation(ptr, mWorld.mResourceSystem, group))
                {
                    ptr.getRefData().getAnimationState().mScriptedAnims = { std::move(*pending) };
                    played = true;
                }
            }
            else if (!ptr.isEmpty())
                played = MWBase::Environment::get().getMechanicsManager()->playAnimationGroup(
                    ptr, Misc::StringUtils::lowerCase(group), mode, 1, scripted);
            persistAnimationState(objectKey(), group, mode, played, scripted);
            return played;
        };

        if (name == "hasmagiceffect" || name == "pme" || name == "playmagiceffectvisuals"
            || name == "sme" || name == "stopmagiceffectvisuals")
        {
            const auto effectArgument = argument(0);
            const auto key = keyFromValue(effectArgument);
            const ESM4::EffectSetting* effect = key ? mStore.search<ESM4::EffectSetting>(*key) : nullptr;
            if (!effect)
            {
                // The native command takes a four-character magic effect code.
                const auto* code = std::get_if<std::int64_t>(&effectArgument);
                if (code && *code >= 0 && *code <= std::numeric_limits<std::uint32_t>::max())
                {
                    const auto& effects = mStore.get<ESM4::EffectSetting>();
                    for (const auto& candidate : effects)
                    {
                        const auto* winner = effects.search(candidate.mId);
                        if (winner && !(winner->mFlags & ESM4::Rec_Deleted)
                            && winner->mEffectCode == static_cast<std::uint32_t>(*code))
                        {
                            effect = winner;
                            break;
                        }
                    }
                }
            }
            if (name == "hasmagiceffect")
            {
                const auto owner = ESM4::runtimeReferenceKey(objectKey());
                const auto* combat = mWorld.getOblivionCombatService();
                const auto* values = combat ? combat->findActorValues(owner) : nullptr;
                if (!effect || !effect->mEffectCode || (effect->mFlags & ESM4::Rec_Deleted) || !values)
                    return std::int64_t(0);
                const auto code = *effect->mEffectCode;
                // Look for application ownership. Scripted actor values can
                // change the same statistics without applying a magic effect.
                if (values->mPassiveAbilities && std::ranges::any_of(*values->mPassiveAbilities,
                        [code](const auto& ability) {
                            return std::ranges::find(ability.mEffects, code, &ESM4::RuntimePassiveValueModifier::mCode)
                                != ability.mEffects.end();
                        }))
                    return std::int64_t(1);
                switch (code)
                {
                    case ESM::fourCC("SEFF"):
                    {
                        const auto program = mScripts.find(sHerdirTortureScript);
                        if (program == mScripts.end())
                            return std::int64_t(0);
                        const auto active = mInstances.find(InstanceKey{ program->second->mUnit.serialize(), owner });
                        return std::int64_t(active != mInstances.end() && active->second.mTimedEffect.has_value());
                    }
                    case ESM::fourCC("CHML"):
                        return std::int64_t(!values->mScrollChameleon.empty() || !values->mSpellChameleon.empty());
                    case ESM::fourCC("WKFI"): return std::int64_t(!values->mFireWeakness.empty());
                    case ESM::fourCC("LGHT"): return std::int64_t(!values->mPotionLightEffects.empty());
                    case ESM::fourCC("WABR"):
                        return std::int64_t(values->mBuoyancy.has_value()
                            || (values->mOwner == ESM4::ActorValueOwner::Player
                                && oblivionPotionWaterBreathing(mWorld.getPlayerPtr()) > 0.f));
                    case ESM::fourCC("FTHR"): return std::int64_t(values->mBuoyancy.has_value());
                    default: return std::int64_t(0);
                }
            }
            if (!effect)
                throw std::runtime_error("Native magic effect visual requires a winning MGEF");
            const auto path = oblivionMagicEffectModel(*effect);
            // Some magic effects have no hit model.
            if (path.empty())
                return std::int64_t(0);
            const bool stop = name == "sme" || name == "stopmagiceffectvisuals";
            const double duration = stop || arguments.size() < 2 ? -1 : ObScript::asNumber(argument(1));
            if (!std::isfinite(duration))
                throw std::runtime_error("Native magic effect visual requires a finite duration");
            const auto owner = ESM4::runtimeReferenceKey(objectKey());
            const bool player = owner == ESM::FormKey::dynamic("player", 1);
            auto* state = player ? nullptr : referenceState(owner);
            if (!player && !state)
                throw std::runtime_error("Native magic effect model requires a persistent reference");
            auto& visuals = player ? mPlayerModelVisuals : state->mCustomState;
            const bool play = !stop && duration != 0;
            // The original stop command matches the model on this reference,
            // including distinct effects that use the same model.
            std::erase_if(visuals, [&](const auto& entry) {
                if (!entry.first.starts_with(ModelEffectDuration))
                    return false;
                const auto suffix = std::string_view(entry.first).substr(ModelEffectDuration.size());
                const auto* saved = mStore.search<ESM4::EffectSetting>(ESM::FormKey::deserialize(suffix));
                return saved && oblivionMagicEffectModel(*saved) == path;
            });
            const Ptr ptr = objectPtr();
            if ((!player || !play) && !ptr.isEmpty() && mWorld.mRendering)
                if (auto* animation = mWorld.mRendering->getAnimation(ptr))
                    animation->removeEffect(std::string(ModelEffectId) + path.value());
            if (play)
            {
                visuals[std::string(ModelEffectDuration) + effect->mFormKey.serialize()] = duration < 0 ? -1. : duration;
                mEffectVisualOwners.insert(owner);
            }
            trace(name + " reference=" + objectKey().serialize() + " effect=" + effect->mFormKey.serialize()
                + " model=" + path.value());
            return std::int64_t(0);
        }
        if (name == "pms" || name == "playmagicshadervisuals"
            || name == "sms" || name == "stopmagicshadervisuals")
        {
            const auto shader = keyFromValue(argument(0));
            const auto* record = shader ? mStore.search<ESM4::EffectShader>(*shader) : nullptr;
            if (!record) throw std::runtime_error("Native magic shader requires a winning EFSH");
            const auto owner = ESM4::runtimeReferenceKey(objectKey());
            const bool player = owner == ESM::FormKey::dynamic("player", 1);
            const bool flame = player && *shader == sAgnonFlameShader;
            // Agnon's player effect can use the particle part of its shader.
            if (!flame && record->mData && !(record->mData->mFlags & ESM4::EffectShaderData::NoMembrane))
                return std::int64_t(0);
            auto* state = player ? nullptr : referenceState(owner);
            if (!player && !state) throw std::runtime_error("Native magic shader requires a persistent reference");
            auto& visuals = player ? mPlayerModelVisuals : state->mCustomState;
            const auto suffix = shader->serialize();
            const bool stop = name == "sms" || name == "stopmagicshadervisuals";
            if (stop)
            {
                visuals.erase(std::string(ShaderAge) + suffix);
                visuals.erase(std::string(ShaderDuration) + suffix);
            }
            else
            {
                if (flame && record->mData)
                {
                    auto particles = *record;
                    particles.mData->mFlags |= ESM4::EffectShaderData::NoMembrane;
                    MWRender::validateOblivionParticleShader(particles);
                }
                else
                    MWRender::validateOblivionParticleShader(*record);
                const double duration = arguments.size() < 2 ? -1 : ObScript::asNumber(argument(1));
                if (!std::isfinite(duration) || (duration < 0 && duration != -1))
                    throw std::runtime_error("Native magic shader requires duration -1 or nonnegative seconds");
                visuals[std::string(ShaderAge) + suffix] = 0.0;
                visuals[std::string(ShaderDuration) + suffix] = duration;
                mEffectVisualOwners.insert(owner);
            }
            // Reissuing PMS restarts this shader without accumulating emitters.
            const Ptr ptr = objectPtr();
            if (!ptr.isEmpty() && mWorld.mRendering)
                if (auto* animation = mWorld.mRendering->getAnimation(ptr))
                    if (auto* model = animation->getObjectRoot())
                        MWRender::removeOblivionParticleShader(*model, suffix);
            trace(name + " reference=" + objectKey().serialize() + " shader=" + suffix);
            return std::int64_t(0);
        }
        if (name == "look" || name == "stoplook")
        {
            const Ptr actor = objectPtr();
            if (actor.isEmpty() || !actor.getClass().isActor())
                throw std::runtime_error("Native Look requires an actor reference");
            ESM4::RuntimeReferenceState* state = referenceState(objectKey());
            if (state == nullptr)
                throw std::runtime_error("Native Look cannot persist its actor reference");
            if (name == "stoplook")
                state->mCustomState.erase("obscript.look_target");
            else
            {
                const auto key = keyFromValue(argument(0));
                if (!key || key->isNull())
                    throw std::runtime_error("Native Look requires a target reference");
                state->mCustomState["obscript.look_target"] = key->serialize();
            }
            trace(name + " actor=" + objectKey().serialize());
            return std::int64_t(0);
        }

        if (name == "menumode" && arguments.empty())
        {
            const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return std::int64_t(windows && windows->isGuiMode());
        }
        if (name == "istimepassing" && arguments.empty())
        {
            const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return std::int64_t(windows && windows->isResting());
        }
        if (name == "ispcsleeping")
        {
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return std::int64_t(windows && windows->getPlayerSleeping());
        }
        if (name == "wakeuppc")
        {
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            if (windows && windows->getPlayerSleeping())
                windows->wakeUpPlayer();
            return std::int64_t(0);
        }
        if (name == "isxbox")
            return std::int64_t(0);
        if (name == "getsecondspassed")
            return context.mSecondsPassed;
        if (name == "scripteffectelapsedseconds" && context.mEvent == sScriptEffectUpdate)
            return context.mSecondsPassed;
        if (name == "dispel" && arguments.size() == 1 && keyFromValue(argument(0)) == sSummonHaskillSpell
            && objectKey() == keyFor(mWorld.getPlayerPtr()))
        {
            const auto script = mScripts.find(sSummonHaskillScript);
            if (script != mScripts.end())
            {
                const auto active = mInstances.find(InstanceKey{ script->second->mUnit.serialize(), objectKey() });
                if (active != mInstances.end() && active->second.mTimedEffect)
                    active->second.mTimedEffect->mRemainingSeconds = 0;
            }
            return std::int64_t(0);
        }
        if (name == "getgamesetting")
        {
            const auto key = keyFromValue(argument(0));
            const auto* setting = key ? mStore.search<ESM4::GameSetting>(*key) : nullptr;
            if (setting)
            {
                if (const auto* value = std::get_if<std::int32_t>(&setting->mData))
                    return double(*value);
                if (const auto* value = std::get_if<float>(&setting->mData))
                    return double(*value);
            }
            return 0.0;
        }
        if (name == "getbuttonpressed")
        {
            if (mMessageBoxOwner.isNull() || mMessageBoxOwner != messageBoxOwner())
                return std::int64_t(-1);
            const int button = MWBase::Environment::get().getWindowManager()->readPressedButton();
            if (button >= 0) mMessageBoxOwner = {};
            return std::int64_t(button);
        }
        if (name == "getself")
            return ObScript::ReferenceValue{ objectKey(), "self" };
        if (name == "getcontainer")
        {
            if (context.mSelf.isDynamic() && context.mSelf.mNamespace == "inventory-script")
            {
                const auto item = ptrFor(context.mSelf);
                const auto player = mWorld.getPlayerPtr();
                const auto& inventory = player.getClass().getInventoryStore(player);
                return ObScript::ReferenceValue{
                    !item.isEmpty() && item.getContainerStore() == &inventory
                        ? ESM::FormKey::dynamic("player", 1) : ESM::FormKey{}, "container"};
            }
            return ObScript::ReferenceValue{ context.mSelf, "self" };
        }
        if (name == "getactionref" || name == "getactionreference")
            return ObScript::ReferenceValue{ context.mActionReference, "actionref" };
        if (name == "isactionref")
        {
            const auto expected = keyFromValue(argument(0));
            return std::int64_t(expected && *expected == context.mActionReference);
        }
        if (name == "getstage")
            return std::int64_t(questState(subjectKey()).mStage);
        if (name == "getstagedone")
        {
            const auto& completed = questState(subjectKey()).mCompletedStages;
            const std::int32_t stage = boundedCount(argument(target ? 0 : 1));
            return std::int64_t(std::binary_search(completed.begin(), completed.end(), stage));
        }
        if (name == "setstage")
        {
            const std::size_t stageArg = target ? 0 : 1;
            setStage(subjectKey(), boundedCount(argument(stageArg)));
            return std::int64_t(0);
        }
        if (name == "startquest" || name == "stopquest")
        {
            questState(subjectKey()).mRunning = name == "startquest";
            return std::int64_t(0);
        }
        if (name == "completequest")
        {
            const auto key = subjectKey();
            if (mStore.search<ESM4::Quest>(key))
            {
                questState(key).mCompleted = true;
                trace("completequest quest=" + key.serialize());
            }
            return std::int64_t(0);
        }
        if (name == "getquestrunning")
            return std::int64_t(questState(subjectKey()).mRunning);
        if (name == "setinchargen")
        {
            const bool enabled = ObScript::asInteger(argument(0)) != 0;
            setOblivionCharacterGenerationTracking(mWorld, enabled);
            mWorld.mGlobalVariables[Globals::sCharGenState].setInteger(enabled ? 1 : -1);
            trace("setinchargen enabled=" + std::string(enabled ? "true" : "false"));
            return std::int64_t(0);
        }
        if (name == "getsleeping")
            return std::int64_t(mWorld.getOblivionSleeping(ESM4::runtimeReferenceKey(objectKey()), objectPtr()));
        if (name == "getsitting")
        {
            const auto key = ESM4::runtimeReferenceKey(objectKey());
            if (key == ESM::FormKey::dynamic("player", 1))
                return std::int64_t(mWorld.getOblivionPlayerSitting());
            return std::int64_t(mWorld.getOblivionSitting(key, objectPtr()));
        }
        if (name == "pushactoraway")
        {
            const auto receiver = keyFromValue(argument(0));
            if (!receiver)
                return std::int64_t(0);
            const auto magnitude = ObScript::asInteger(argument(1));
            if (magnitude < std::numeric_limits<std::int32_t>::min()
                || magnitude > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV110", "PushActorAway magnitude is outside int32", name);
            const bool applied = mWorld.pushOblivionActorAway(
                objectPtr(), ptrFor(*receiver), static_cast<std::int32_t>(magnitude));
            trace("pushactoraway source=" + objectKey().serialize() + " actor=" + receiver->serialize()
                + " magnitude=" + std::to_string(magnitude) + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(0);
        }
        if ((name == "addspell" || name == "removespell") && !arguments.empty())
        {
            const auto actor = objectPtr();
            const auto key = keyFromValue(argument(0));
            const auto* spell = key ? mStore.search<ESM4::Spell>(*key) : nullptr;
            auto* combat = mWorld.getOblivionCombatService();
            // An altar can grant abilities to a disabled creature before Enable.
            // Construct its low-process values without making the actor visible.
            if (name == "addspell" && !actor.isEmpty() && actor.getType() == ESM::REC_CREA4 && spell
                && (isNonPlayerScriptedPassiveValueAbility(*spell) || resolveOblivionHealthAbility(*spell)))
                ensureScriptActorValues(objectKey());
            const auto* current = combat ? combat->findActorValues(objectKey()) : nullptr;
            if (!actor.isEmpty() && actor == mWorld.getPlayerPtr() && spell && key->isContent()
                && isPlayerSpellbookEntry(*spell))
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                mWorld.mOblivionRuntimeState->mVersion = ESM4::CurrentRuntimeStateVersion;
                const bool known = name == "addspell";
                mWorld.mOblivionRuntimeState->mPlayerSpellOverrides[*key] = known;
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                {
                    if (!known && windows->getSelectedSpell() == ESM::RefId(spell->mId))
                        windows->unsetSelectedSpell();
                    windows->updateSpellWindow();
                }
                trace(name + " actor=" + objectKey().serialize() + " spell=" + key->serialize());
                return std::int64_t(0);
            }
            if (!actor.isEmpty() && actor == mWorld.getPlayerPtr() && spell && supportsScriptedAbility(*spell))
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                mWorld.mOblivionRuntimeState->mVersion = ESM4::CurrentRuntimeStateVersion;
                auto& owned = mWorld.mOblivionRuntimeState->mPlayerScriptedAbilities;
                const bool adding = name == "addspell";
                const bool changed = adding ? owned.insert(*key).second : owned.erase(*key) != 0;
                if (changed && *key == sAgnonFlameSpell)
                {
                    const auto& program = mScripts.at(sAgnonFlameEffect);
                    const auto player = keyFor(actor);
                    execute(program, player, player, adding ? sScriptEffectStart : sScriptEffectFinish, player);
                    if (!adding)
                        mInstances.erase(InstanceKey{ program->mUnit.serialize(), player });
                }
                trace(name + " actor=" + objectKey().serialize() + " spell=" + key->serialize());
                return std::int64_t(0);
            }
            if (!actor.isEmpty() && actor == mWorld.getPlayerPtr() && current && spell
                && isPlayerPassiveValueAbility(*spell))
            {
                const auto settings = resolveOblivionPlayerDynamicBaseSettings(mStore);
                if (name == "addspell")
                {
                    const std::array requested{*key};
                    const auto abilities = resolveOblivionPassiveAbilityInputs(mStore, requested);
                    combat->grantPlayerPassiveAbilities(mWorld.getPlayer(), abilities, settings);
                }
                else if (current->mPassiveAbilities)
                {
                    const auto found = std::ranges::find(*current->mPassiveAbilities, *key, &ESM4::RuntimePassiveAbility::mSpell);
                    if (found != current->mPassiveAbilities->end())
                    {
                        const std::array owned{*found};
                        const auto order = resolveOblivionPlayerPassiveRemovalOrder(mStore, owned);
                        for (const auto& effect : order)
                            combat->removePlayerPassiveEffect(mWorld.getPlayer(), *key, effect.mEffectIndex, settings);
                    }
                }
                trace(name + " actor=" + objectKey().serialize() + " spell=" + key->serialize());
                return std::int64_t(0);
            }
            if (!actor.isEmpty() && current && current->mOwner == ESM4::ActorValueOwner::NonPlayer && spell)
            {
                if (actor.getType() == ESM::REC_NPC_4 && resolveOblivionLoopingVisualAbility(mStore, *spell))
                {
                    const auto owner = objectKey();
                    auto* state = referenceState(owner);
                    if (!state)
                        throw ObScript::RuntimeError("OBSV110", "Actor visual ability requires a persistent reference", name);
                    const std::string visualKey(OblivionActorVisualAbilityKey);
                    auto& custom = state->mCustomState;
                    const auto existing = custom.find(visualKey);
                    const auto identity = key->serialize();
                    const bool active = existing != custom.end() && existing->second == ESM4::RuntimeValue(identity);
                    const bool adding = name == "addspell";
                    if (adding == active)
                        return std::int64_t(0);
                    if (adding)
                        custom[visualKey] = identity;
                    else
                        custom.erase(existing);
                    if (mWorld.mRendering)
                        if (auto* animation
                            = dynamic_cast<MWRender::ESM4EquipmentAnimation*>(mWorld.mRendering->getAnimation(actor)))
                            animation->refreshEquipment();
                    trace(name + " actor=" + owner.serialize() + " spell=" + key->serialize());
                    return std::int64_t(0);
                }
                if (const auto weakness = resolveOblivionMagicWeaknessAbility(*spell))
                {
                    const auto owner = objectKey();
                    auto* state = referenceState(owner);
                    if (!state)
                        throw ObScript::RuntimeError("OBSV110", "Magic weakness requires a persistent reference", name);
                    const auto ownedKey = std::string(OblivionMagicWeaknessAbilityPrefix) + key->serialize();
                    const bool adding = name == "addspell";
                    if (adding == state->mCustomState.contains(ownedKey))
                        return std::int64_t(0);

                    auto custom = state->mCustomState;
                    if (adding)
                        custom[ownedKey] = static_cast<double>(weakness->mDamagePerSecond);
                    else
                        custom.erase(ownedKey);
                    auto values = *current;
                    values.mValues[64] = ESM4::changeActorValueModifier(values.mValues[64], values.mOwner,
                        64, ESM4::ActorValueModifier::Maximum, adding ? -weakness->mWeakness : weakness->mWeakness);
                    combat->publishNonPlayerValues(actor, std::move(values));
                    state->mCustomState.swap(custom);
                    if (adding)
                    {
                        const bool essential = actor.getClass().isEssential(actor);
                        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(mStore)
                                                        : ESM4::EssentialRecoverySettings{};
                        // The first damage tick applies even when innate regeneration matches the subsequent rate.
                        combat->changeNonPlayerHealth(actor, -weakness->mDamagePerSecond, {}, essential, recovery);
                    }
                    trace(name + " actor=" + owner.serialize() + " spell=" + key->serialize());
                    return std::int64_t(0);
                }
                if (const auto health = resolveOblivionHealthAbility(*spell); health && !health->mHasParalysisResistance)
                {
                    const auto owner = objectKey();
                    const auto ownedKey = std::string(OblivionHealthAbilityPrefix) + key->serialize();
                    const bool adding = name == "addspell";
                    const auto baseSpells = oblivionActorBaseSpells(mStore, current->mBase);
                    const bool innate = health->mFortify == 0.f
                        && std::ranges::find(baseSpells, spell->mId) != baseSpells.end();
                    auto* state = referenceState(owner);
                    if (!state)
                        throw ObScript::RuntimeError("OBSV110", "Health ability requires a persistent reference", name);
                    const auto removedKey = oblivionRemovedSpellKey(*key);
                    const bool active = (innate && !state->mCustomState.contains(removedKey))
                        || state->mCustomState.contains(ownedKey);
                    if (adding == active)
                        return std::int64_t(0);

                    auto custom = state->mCustomState;
                    if (innate)
                    {
                        custom.erase(ownedKey);
                        if (adding)
                            custom.erase(removedKey);
                        else
                            custom[removedKey] = true;
                    }
                    else if (adding)
                        custom[ownedKey] = static_cast<double>(health->mRestorePerSecond);
                    else
                        custom.erase(ownedKey);

                    if (health->mFortify != 0.f)
                    {
                        auto values = *current;
                        values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner,
                            8, ESM4::ActorValueModifier::Maximum, adding ? health->mFortify : -health->mFortify);
                        combat->publishNonPlayerValues(actor, std::move(values));
                    }
                    state->mCustomState.swap(custom);
                    trace(name + " actor=" + owner.serialize() + " spell=" + key->serialize());
                    return std::int64_t(0);
                }
            }
            if (!actor.isEmpty() && current && current->mOwner == ESM4::ActorValueOwner::NonPlayer
                && spell && isNonPlayerScriptedPassiveValueAbility(*spell))
            {
                const std::array requested{*key};
                const auto ability = resolveOblivionPassiveAbilityInputs(mStore, requested).front();
                auto values = *current;
                if (!values.mPassiveAbilities)
                    values.mPassiveAbilities.emplace();
                auto& owned = *values.mPassiveAbilities;
                const auto found = std::ranges::find(owned, *key, &ESM4::RuntimePassiveAbility::mSpell);
                const bool adding = name == "addspell";
                auto* reference = referenceState(objectKey());
                if (!reference)
                    throw ObScript::RuntimeError("OBSV110", "NPC spell requires a persistent reference", name);
                auto custom = reference->mCustomState;
                if (adding)
                    custom.erase(oblivionRemovedSpellKey(*key));
                else
                    custom[oblivionRemovedSpellKey(*key)] = true;
                if (const auto health = resolveOblivionHealthAbility(*spell); health && health->mHasParalysisResistance)
                {
                    const auto baseSpells = oblivionActorBaseSpells(mStore, current->mBase);
                    const auto restoreKey = std::string(OblivionHealthAbilityPrefix) + key->serialize();
                    if (adding && std::ranges::find(baseSpells, spell->mId) == baseSpells.end())
                        custom[restoreKey] = static_cast<double>(health->mRestorePerSecond);
                    else
                        custom.erase(restoreKey);
                }
                if (adding == (found == owned.end()))
                {
                    const auto apply = [&](std::uint8_t av, float magnitude) {
                        values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner,
                            av, ESM4::ActorValueModifier::Maximum, magnitude);
                    };
                    if (adding)
                    {
                        auto& grant = owned.emplace_back(ESM4::RuntimePassiveAbility{*key, {}});
                        for (const auto& effect : ability.mEffects)
                        {
                            const auto av = static_cast<std::uint8_t>(effect.mValues.mActorValue);
                            const float magnitude = effect.mValues.mMagnitude;
                            const float delta = (effect.mFlags & 4) ? -magnitude : magnitude;
                            apply(av, delta);
                            // Elemental shields also contribute to physical defense.
                            if (isElementalShield(effect.mCode))
                                apply(43, delta);
                            grant.mEffects.push_back({effect.mEffectIndex, effect.mCode, av, delta, magnitude});
                        }
                    }
                    else
                    {
                        for (const auto& effect : found->mEffects)
                        {
                            apply(effect.mActorValue, -effect.mStoredMagnitude);
                            if (isElementalShield(effect.mCode))
                                apply(43, -effect.mStoredMagnitude);
                        }
                        owned.erase(found);
                    }
                    combat->publishNonPlayerValues(actor, std::move(values));
                    trace(name + " actor=" + objectKey().serialize() + " spell=" + key->serialize());
                }
                reference->mCustomState.swap(custom);
                return std::int64_t(0);
            }
            if (name == "addspell" && !actor.isEmpty() && current && current->mOwner == ESM4::ActorValueOwner::NonPlayer
                && spell && !(spell->mFlags & ESM4::Rec_Deleted) && spell->mData
                && spell->mData->mType == 4 && spell->mEffects.size() == 1)
            {
                const auto& effect = spell->mEffects.front();
                const auto* life = combat->findActorLife(objectKey());
                if (life && effect.mId == ESM::fourCC("DGHE") && effect.mActorValue == 8 && effect.mRange == 0
                    && effect.mArea == 0 && effect.mDuration == 0 && effect.mMagnitude > 0 && !effect.mScriptEffect)
                {
                    // A zero-duration self effect applies damage through the actor's own lifecycle.
                    if (life->mPhase == ESM4::ActorLifePhase::Alive)
                    {
                        const bool essential = actor.getClass().isEssential(actor);
                        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(mStore)
                                                        : ESM4::EssentialRecoverySettings{};
                        combat->changeNonPlayerHealth(actor, -static_cast<float>(effect.mMagnitude), objectKey(),
                            essential, recovery);
                        trace(name + " actor=" + objectKey().serialize() + " spell=" + key->serialize());
                    }
                    return std::int64_t(0);
                }
            }
        }
        if (name == "setclass")
        {
            const auto actor = ESM4::runtimeReferenceKey(objectKey());
            const auto base = mWorld.getOblivionReferenceBaseKey(actor);
            const auto actorClass = keyFromValue(argument(0));
            auto* combat = mWorld.getOblivionCombatService();
            if (!base || !actorClass || !combat || actor == ESM::FormKey::dynamic("player", 1)
                || !mStore.search<ESM4::Npc>(*base))
                return std::int64_t(0);
            const auto player = mWorld.getPlayerPtr();
            const int level = player.getClass().getCreatureStats(player).getLevel();
            if (level < 1 || level > std::numeric_limits<std::uint16_t>::max())
                throw ObScript::RuntimeError("OBSV117", "SetClass requires a valid native player level", name);
            combat->setActorClass(*base, *actorClass, mStore, static_cast<std::uint16_t>(level),
                mWorld.mWorldModel.getResidentPtrs());
            trace("setclass actor=" + actor.serialize() + " base=" + base->serialize()
                + " class=" + actorClass->serialize());
            return std::int64_t(0);
        }
        if (name == "setactorfullname" || name == "setlevel")
        {
            const auto base = mWorld.getOblivionReferenceBaseKey(objectKey());
            auto* combat = mWorld.getOblivionCombatService();
            if (!base || !combat || arguments.empty())
                return std::int64_t(0);
            const auto* npc = mStore.search<ESM4::Npc>(*base);
            const auto* creature = mStore.search<ESM4::Creature>(*base);
            if (!npc && !creature)
                return std::int64_t(0);
            const auto kind = npc ? ESM4::ActorBaseKind::Npc : ESM4::ActorBaseKind::Creature;
            if (name == "setactorfullname")
                combat->setActorFullName(*base, kind, ObScript::valueString(argument(0)));
            else
            {
                const auto& config = npc ? npc->mBaseConfig.tes4 : creature->mBaseConfig.tes4;
                ESM4::RuntimeActorLevel level{config.levelOrOffset,
                    (config.flags & ESM4::Npc::TES4_PCLevelOffset) != 0, config.calcMin, config.calcMax};
                if (const auto* saved = combat->findActorBase(*base); saved && saved->mLevel)
                    level = *saved->mLevel;
                level.mLevelOrOffset = static_cast<std::int16_t>(ObScript::asInteger(argument(0)));
                if (arguments.size() >= 2 && ObScript::asInteger(argument(1)) != 0)
                    level.mScaled = true;
                if (arguments.size() >= 3 && ObScript::asInteger(argument(2)) != -1)
                {
                    level.mScaled = true;
                    level.mMinimum = static_cast<std::uint16_t>(ObScript::asInteger(argument(2)));
                }
                if (arguments.size() >= 4 && ObScript::asInteger(argument(3)) != -1)
                {
                    level.mScaled = true;
                    level.mMaximum = static_cast<std::uint16_t>(ObScript::asInteger(argument(3)));
                }
                const Ptr player = mWorld.getPlayerPtr();
                const int playerLevel = player.getClass().getCreatureStats(player).getLevel();
                if (playerLevel < 1 || playerLevel > std::numeric_limits<std::uint16_t>::max())
                    throw ObScript::RuntimeError("OBSV117", "SetLevel requires a valid native player level", name);
                if (ESM4::runtimeReferenceKey(objectKey()) == ESM::FormKey::dynamic("player", 1))
                {
                    const auto updated = oblivionActorLevelConfig(config, &level);
                    player.getClass().getCreatureStats(player).setLevel(ESM4::resolveActorLevel(updated, playerLevel));
                    return std::int64_t(0);
                }
                combat->setActorLevel(*base, kind, level, mStore, static_cast<std::uint16_t>(playerLevel),
                    mWorld.mWorldModel.getResidentPtrs());
            }
            return std::int64_t(0);
        }
        if (name == "setignorefriendlyhits")
        {
            const auto key = objectKey();
            const bool applied = !arguments.empty()
                && mWorld.setOblivionIgnoreFriendlyHits(key, boundedCount(argument(0)));
            trace("setignorefriendlyhits ref=" + key.serialize()
                + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(0);
        }
        if (name == "getignorefriendlyhits")
            return std::int64_t(mWorld.getOblivionIgnoreFriendlyHits(objectKey()).value_or(false));
        if (name == "addtopic")
        {
            const auto key = keyFromValue(argument(0));
            const auto* topic = key ? mStore.search<ESM4::Dialogue>(*key) : nullptr;
            if (!topic || (topic->mFlags & ESM4::Rec_Deleted))
                throw ObScript::RuntimeError("OBSV115", "AddTopic requires a native DIAL", name);
            MWBase::Environment::get().getDialogueManager()->addTopic(ESM::RefId(topic->mId));
            trace("addtopic topic=" + key->serialize());
            return std::int64_t(0);
        }
        if (name == "autosave")
        {
            MWBase::Environment::get().getStateManager()->requestAutosave();
            trace("autosave requested");
            return std::int64_t(0);
        }

        if (name == "enable" || name == "disable")
        {
            const ESM::FormKey key = objectKey();
            const auto& forms = mStore.getFormKeyIndex();
            if (const auto* record = forms.resolve(key); record && record->mEnableParent
                && forms.resolve(*record->mEnableParent))
            {
                const auto* state = std::as_const(*this).referenceState(key);
                // Direct commands on a linked placement leave its parent in control.
                // A materialized leveled actor can still disable itself.
                if (!state || !state->mCustomState.contains("native.levelled_actor.level"))
                    return std::int64_t(0);
            }
            Ptr ptr = ptrFor(key);
            // Disabled references in a loaded cell need not have entered the
            // Ptr registry. Update their actual RefData and scene membership,
            // not just the saved native flag that capture would overwrite.
            if (ptr.isEmpty())
                if (const auto id = mResolver.toFormId(key))
                    ptr = mWorld.mWorldModel.getResidentPtr(*id);
            const bool enabled = name == "enable";
            const bool liveChanged = !ptr.isEmpty() && ptr.isInCell() && ptr.getRefData().isEnabled() != enabled;
            bool changed = liveChanged;
            if (ESM4::RuntimeReferenceState* state = referenceState(key))
            {
                changed = changed || state->mEnabled != enabled;
                mWorld.setOblivionSavedReferenceEnabled(*state, enabled);
            }
            // GameMode scripts commonly repeat Enable/Disable every frame.
            // Only a changed root can change its enable-parent descendants;
            // a no-op must not scan all resident cells and saved references.
            if (liveChanged)
            {
                if (enabled)
                {
                    mWorld.enable(ptr);
                    // The original selects before the caller can change the package conditions.
                    if (auto* ai = oblivionAi(); ai && ai->handles(ptr) && ptr != mWorld.getPlayerPtr())
                        ai->evaluatePackage(ptr);
                }
                else
                    mWorld.disable(ptr);
            }
            else if (changed)
                mWorld.propagateOblivionEnableChange(key, enabled);
            if (changed)
                trace(name + " ref=" + key.serialize());
            return std::int64_t(0);
        }
        if (name == "getdisabled")
            return std::int64_t(!mWorld.getOblivionReferenceEnabled(objectKey(), referenceQueryIndex()).value_or(true));
        if (name == "activate")
        {
            // An explicitly null parent ends a trap chain; it must not fall
            // back to the current script's reference.
            const ESM::FormKey key = target ? keyFromValue(*target).value_or(ESM::FormKey{}) : context.mSelf;
            const Ptr ptr = ptrFor(key);
            auto activator = keyFromValue(argument(0)).value_or(ESM::FormKey{});
            if (activator.isNull() && key == context.mSelf)
                activator = context.mActionReference;
            if (activator.isNull())
            {
                if (const auto* state = std::as_const(*this).referenceState(key))
                {
                    const auto last = state->mCustomState.find("obscript.last_activator");
                    if (last != state->mCustomState.end())
                        if (const auto* saved = std::get_if<std::string>(&last->second))
                            activator = ESM::FormKey::deserialize(*saved);
                }
            }
            const Ptr actor = ptrFor(activator);
            if (ptr.isEmpty() || actor.isEmpty() || !actor.getRefData().isEnabled())
                return std::int64_t(0);
            // The second argument explicitly requests the target's OnActivate.
            // Trap chains pass another activator (not necessarily an actor) as
            // the first argument; preserve it for GetActionRef/IsActionRef.
            if (ObScript::asInteger(argument(1)) != 0 && dispatchObjectEvent(ptr, "onactivate", actor))
            {
                trace("activate-script ref=" + key.serialize() + " activator=" + activator.serialize());
                return std::int64_t(0);
            }
            activateFromScript(key, ptr, actor);
            trace("activate-default ref=" + key.serialize());
            return std::int64_t(0);
        }
        // Original TrapUpdate (command 0x110c) returns success without work
        // at 00977C50. Trap damage belongs to collision processing, not this
        // legacy script call. In particular it must not replay contact damage.
        if (name == "trapupdate")
            return std::int64_t(0);
        if (name == "pcb" || name == "purgecellbuffers")
        {
            mWorld.getWorldScene().purgeCellBuffers();
            return std::int64_t(0);
        }
        if (name == "reset3dstate")
        {
            // The sigil fire and beam activators request a fresh model and pose.
            const auto key = objectKey();
            const auto* ref = mStore.search<ESM4::Reference>(key);
            if (ref && mStore.search<ESM4::Activator>(ref->mBaseKey))
            {
                const Ptr ptr = objectPtr();
                const bool attached = !ptr.isEmpty() && ptr.getRefData().getBaseNode();
                if (attached)
                    mWorld.mWorldScene->removeObjectFromScene(ptr);
                if (!ptr.isEmpty())
                    ptr.getRefData().getAnimationState().mScriptedAnims.clear();
                if (auto* state = referenceState(key))
                    std::erase_if(state->mCustomState,
                        [](const auto& entry) { return entry.first.starts_with("obscript.animation_"); });
                auto& poses = mWorld.mOblivionAnimatedReferenceStates;
                if (poses && poses->contains(key))
                {
                    auto updated = std::make_shared<World::NativeAnimatedReferenceStates>(*poses);
                    updated->erase(key);
                    poses = std::move(updated);
                }
                if (attached)
                    mWorld.mWorldScene->addObjectToScene(ptr);
                trace("reset3dstate ref=" + key.serialize());
                return std::int64_t(0);
            }
        }
        if (name == "playgroup")
        {
            const Ptr ptr = objectPtr();
            const std::size_t groupArg = 0;
            const std::string group = ObScript::valueString(argument(groupArg));
            const int mode = static_cast<int>(ObScript::asInteger(argument(groupArg + 1)));
            const bool played = playAnimation(ptr, group, mode);
            trace("playgroup ref=" + objectKey().serialize() + " group=" + group
                + " played=" + (played ? "true" : "false"));
            return std::int64_t(played);
        }
        if (name == "triggerhitshader")
        {
            const float strength = arguments.empty() ? 1.f : static_cast<float>(ObScript::asNumber(argument(0)));
            if (mWorld.mRendering && strength > 0.f)
                mWorld.mRendering->getPostProcessor()->getStateUpdater()->triggerOblivionHitShader(strength);
            trace("triggerhitshader strength=" + std::to_string(strength));
            return std::int64_t(0);
        }
        if (name == "pickidle")
            return std::int64_t(playSelectedIdle(objectPtr(), std::nullopt));
        if (name == "isidleplaying")
        {
            const Ptr actor = objectPtr();
            if (actor.isEmpty() || !actor.getClass().isActor())
                return std::int64_t(0);
            const auto group = selectedIdleAnimation(actor);
            return std::int64_t(!group.empty() && MWBase::Environment::get().getMechanicsManager()
                ->checkAnimationPlaying(actor, group));
        }
        if (name == "isanimplaying")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty()) return std::int64_t(0);
            // An activator can queue two groups in one script tick. The last
            // requested group may still be waiting for the first one to finish.
            if (arguments.empty() && !ptr.getClass().isActor())
                return std::int64_t(MWBase::Environment::get().getMechanicsManager()->checkAnimationPlaying(ptr, {}));
            std::string group;
            if (arguments.empty())
            {
                // Actor polls track the scripted group independently of locomotion.
                const auto* state = std::as_const(*this).referenceState(objectKey());
                if (!state) return std::int64_t(0);
                const auto entry = state->mCustomState.find("obscript.animation_group");
                if (entry == state->mCustomState.end()) return std::int64_t(0);
                const auto* current = std::get_if<std::string>(&entry->second);
                if (!current) return std::int64_t(0);
                group = *current;
            }
            else
                group = ObScript::valueString(arguments.front());
            if (group.empty()) return std::int64_t(0);
            return std::int64_t(MWBase::Environment::get().getMechanicsManager()->checkAnimationPlaying(
                ptr, Misc::StringUtils::lowerCase(group)));
        }
        if (name == "essentialdeathreload")
        {
            MWBase::Environment::get().getStateManager()->requestDefeatReload(ObScript::valueString(argument(0)));
            return std::int64_t(0);
        }
        if (name == "message" || name == "messagebox")
        {
            NativeMessageFormatter formatter(arguments);
            formatter.process(ObScript::valueString(argument(0)));
            auto buttons = name == "messagebox" ? formatter.buttons() : std::vector<std::string>{};
            const auto windows = MWBase::Environment::get().getWindowManager();
            if (name == "messagebox" && buttons.empty())
                buttons.emplace_back(windows->getGameSettingString("sDone", "Done"));
            if (buttons.empty())
                windows->messageBox(formatter.text());
            else
            {
                windows->interactiveMessageBox(formatter.text(), buttons);
                mMessageBoxOwner = messageBoxOwner();
            }
            trace(name + " text=" + formatter.text() + " buttons=" + std::to_string(buttons.size()));
            return std::int64_t(0);
        }
        if (name == "getrandompercent")
        {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat)
                throw std::runtime_error("Native GetRandomPercent requires the native random authority");
            return std::int64_t(combat->drawNativeRandom() % 100);
        }

        if (name == "drop" && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
        {
            const auto base = keyFromValue(argument(0));
            const auto id = base ? mResolver.toFormId(*base) : std::nullopt;
            const Ptr actor = objectPtr();
            if (!id || actor.isEmpty() || !actor.isInCell() || !actor.getClass().isActor())
                return std::int64_t(0);
            const auto itemId = OblivionProfileServices::sharedItemId(mWorld.mStore, ESM::RefId(*id));
            int remaining = boundedCount(argument(1));
            auto& inventory = actor.getClass().getInventoryStore(actor);
            while (remaining > 0)
            {
                const Ptr stack = inventory.search(itemId);
                if (stack.isEmpty())
                    break;
                const int count = std::min(remaining, stack.getCellRef().getCount());
                if (!mWorld.placeOblivionItemAt(actor, *base, stack, count))
                    break;
                remaining -= count;
                trace("drop owner=" + objectKey().serialize() + " item=" + base->serialize()
                    + " count=" + std::to_string(count));
            }
            return std::int64_t(0);
        }
        if (name == "removeallitems")
        {
            const auto targetKey = keyFromValue(argument(0));
            const auto destination = targetKey ? ptrFor(*targetKey) : Ptr{};
            if (targetKey && destination.isEmpty())
                throw ObScript::RuntimeError("OBSV118", "RemoveAllItems destination could not be resolved", name);
            removeAllItems(objectPtr(), destination, ObScript::asInteger(argument(1)) != 0);
            return std::int64_t(0);
        }
        if (name == "additem" || name == "removeitem" || name == "getitemcount")
        {
            const std::size_t itemArg = 0;
            const ESM::FormKey owner = objectKey();
            const auto item = keyFromValue(argument(itemArg));
            if (!item)
                return std::int64_t(0);
            if (mWorld.getGameProfile() == ESM::GameProfile::Oblivion && name != "getitemcount")
            {
                const auto count = boundedCount(argument(itemArg + 1));
                if (count == 0 || (name == "removeitem" && count < 0))
                {
                    trace(name + " owner=" + owner.serialize() + " item=" + item->serialize() + " count=0");
                    return std::int64_t(0);
                }
            }
            if (owner == ESM::FormKey::dynamic("player", 1))
            {
                if (name == "getitemcount")
                {
                    const auto count = mWorld.oblivionPlayerItemCount(*item);
                    return std::int64_t(count);
                }
                const auto requested = boundedCount(argument(itemArg + 1));
                if (name == "additem" && requested < 0
                    && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
                    throw std::invalid_argument("Native AddItem negative-count delta semantics are unsupported");
                const std::int32_t count = std::max<std::int32_t>(1, requested);
                if (name == "additem" && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
                {
                    if (const auto* list = mStore.get<ESM4::LevelledItem>().search(*item))
                    {
                        const Ptr player = mWorld.getPlayerPtr();
                        const int level = player.getClass().getCreatureStats(player).getLevel();
                        const auto rewards = expandOblivionLevelledItems(mStore, {{list->mId.toUint32(), count}},
                            level, mWorld.mPrng);
                        for (const auto& reward : rewards)
                        {
                            const auto base = mResolver.toFormKey(ESM::FormId::fromUint32(reward.item));
                            const int added = mWorld.oblivionChangePlayerInventory(base, reward.count, {}, true);
                            trace("additem owner=" + owner.serialize() + " list=" + item->serialize()
                                + " item=" + base.serialize() + " count=" + std::to_string(added));
                        }
                        return std::int64_t(0);
                    }
                }
                const bool instanceEvent = name == "additem" && count == 1 && hasInventoryAddEvent(*item);
                const int changed = mWorld.oblivionChangePlayerInventory(*item,
                    name == "additem" ? count : -count, {}, instanceEvent);
                trace(name + " owner=" + owner.serialize() + " item=" + item->serialize()
                    + " count=" + std::to_string(changed));
                if (name == "additem" && changed > 0 && !instanceEvent)
                {
                    dispatchBaseEvent(*item, "onadd", owner);
                }
                return std::int64_t(0);
            }
            if (name == "getitemcount" && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
            {
                const Ptr actor = ptrFor(owner);
                if (nativeInventoryOwner(actor))
                {
                    const auto id = mResolver.toFormId(*item);
                    const auto count = id ? oblivionInventoryItemCount(actor.getClass().getContainerStore(actor),
                                                OblivionProfileServices::sharedItemId(mWorld.mStore, ESM::RefId(*id)))
                                          : std::int64_t(0);
                    return count;
                }
            }
            if (name == "additem" && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
            {
                const Ptr actor = ptrFor(owner);
                if (nativeInventoryOwner(actor))
                {
                    const auto count = boundedCount(argument(itemArg + 1));
                    const auto* list = count > 0 ? mStore.get<ESM4::LevelledItem>().search(*item) : nullptr;
                    const auto add = [&](const ESM::FormKey& base, int quantity) {
                        const int added = mWorld.oblivionAddNativeInventoryItem(actor, base, quantity);
                        const std::string listContext = list ? " list=" + item->serialize() : std::string{};
                        trace(name + " owner=" + owner.serialize() + listContext + " item=" + base.serialize()
                            + " count=" + std::to_string(added));
                        if (added > 0)
                        {
                            auto inventory = mWorld.captureOblivionInventory(actor);
                            if (auto* current = referenceState(owner))
                                current->mInventory = std::move(inventory);
                            dispatchBaseEvent(base, "onadd", owner);
                        }
                    };
                    if (list)
                    {
                        const auto player = mWorld.getPlayerPtr();
                        const int level = player.getClass().getCreatureStats(player).getLevel();
                        const auto rewards = expandOblivionLevelledItems(
                            mStore, {{list->mId.toUint32(), count}}, level, mWorld.mPrng);
                        for (const auto& reward : rewards)
                            add(mResolver.toFormKey(ESM::FormId::fromUint32(reward.item)), reward.count);
                    }
                    else
                        add(*item, count);
                    return std::int64_t(0);
                }
            }
            if (name == "removeitem" && mWorld.getGameProfile() == ESM::GameProfile::Oblivion)
            {
                const Ptr actor = ptrFor(owner);
                if (nativeInventoryOwner(actor))
                {
                    const auto count = boundedCount(argument(itemArg + 1));
                    const int removed = mWorld.oblivionRemoveNativeInventoryItem(actor, *item, count);
                    if (removed > 0)
                    {
                        auto inventory = mWorld.captureOblivionInventory(actor);
                        // Reacquire after observers, which may mutate saved references.
                        if (auto* current = referenceState(owner))
                            current->mInventory = std::move(inventory);
                    }
                    trace(name + " owner=" + owner.serialize() + " item=" + item->serialize()
                        + " count=" + std::to_string(removed));
                    return std::int64_t(0);
                }
            }
            ESM4::RuntimeReferenceState* state = referenceState(owner);
            if (!state)
                return std::int64_t(0);
            if (name == "getitemcount")
                return std::int64_t(ESM4::inventoryCount(state->mInventory, *item));
            const std::int32_t count = std::max<std::int32_t>(1, boundedCount(argument(itemArg + 1)));
            if (name == "additem")
            {
                ESM4::RuntimeInventoryItem added;
                added.mBase = *item;
                added.mCount = count;
                if (const std::optional<ESM::FormId> id = mResolver.toFormId(*item))
                    if (auto definition = OblivionProfileServices::itemDefinition(mWorld.mStore, ESM::RefId(*id)))
                    {
                        added.mCondition = definition->mMaxCondition;
                        added.mCharge = definition->mMaxCharge;
                    }
                ESM4::addInventoryItem(state->mInventory, std::move(added));
            }
            else
            {
                std::vector<ESM::FormKey> owners;
                for (const auto& stack : state->mInventory)
                    if (stack.mBase == *item && !stack.mScriptOwner.isNull())
                        owners.push_back(stack.mScriptOwner);
                ESM4::removeInventoryItem(state->mInventory, *item, count);
                for (const auto& script : owners)
                    if (std::ranges::find(state->mInventory, script, &ESM4::RuntimeInventoryItem::mScriptOwner)
                        == state->mInventory.end())
                        retireConsumedInventoryOwner(script);
            }
            trace(name + " owner=" + owner.serialize() + " item=" + item->serialize()
                + " count=" + std::to_string(count));
            if (name == "additem")
                dispatchBaseEvent(*item, "onadd", owner);
            return std::int64_t(0);
        }

        if (name == "getequipped")
        {
            const auto item = keyFromValue(argument(0));
            if (!item)
                return std::int64_t(0);
            const auto owner = ESM4::runtimeReferenceKey(objectKey());
            const Ptr actor = ptrFor(owner);
            bool equipped = false;
            if (!actor.isEmpty() && (actor == mWorld.getPlayerPtr()
                || actor.getType() == ESM::REC_NPC_4 || actor.getType() == ESM::REC_CREA4))
                equipped = mWorld.oblivionActorItemEquipped(actor, *item);
            else if (const auto* state = referenceState(owner))
                equipped = std::ranges::any_of(state->mInventory, [&](const auto& entry) {
                    return entry.mBase == *item && entry.mCount > 0 && entry.mEquippedSlots != 0;
                });
            if (context.mEvent == "onactivate")
                trace("getequipped owner=" + owner.serialize() + " item=" + item->serialize()
                    + " equipped=" + (equipped ? "true" : "false"));
            return std::int64_t(equipped);
        }

        if (name == "equipitem" || name == "unequipitem")
        {
            const auto item = keyFromValue(argument(0));
            if (!item)
                return std::int64_t(0);
            const bool equip = name == "equipitem";
            const ESM::FormKey owner = objectKey();
            bool changed = false;
            if (owner == ESM::FormKey::dynamic("player", 1))
                changed = mWorld.oblivionEquipPlayerItem(*item, equip);
            else if (ESM4::RuntimeReferenceState* state = referenceState(owner))
            {
                const Ptr actor = ptrFor(owner);
                const bool liveNativeActor = !actor.isEmpty()
                    && (actor.getType() == ESM::REC_NPC_4 || actor.getType() == ESM::REC_CREA4);
                if (liveNativeActor)
                {
                    changed = mWorld.oblivionEquipActorItem(actor, *item, equip);
                    // Controller/equipment callbacks may reenter native state.
                    state = referenceState(owner);
                    if (!state)
                        throw ObScript::RuntimeError("OBSV118", "Native equipment owner disappeared", name);
                }
                if (equip && (!liveNativeActor || changed))
                {
                    if (const std::optional<ESM::FormId> id = mResolver.toFormId(*item))
                        if (auto definition
                            = OblivionProfileServices::itemDefinition(mWorld.mStore, ESM::RefId(*id)))
                        {
                            definition->mBase = *item;
                            const bool projected = ESM4::equipInventoryItem(state->mInventory, *definition);
                            if (!liveNativeActor)
                                changed = projected;
                        }
                }
                else if (!equip && (!liveNativeActor || changed))
                {
                    const bool projected = ESM4::unequipInventoryItem(state->mInventory, *item);
                    if (!liveNativeActor)
                        changed = projected;
                }
                if (changed)
                {
                    if (!actor.isEmpty() && mWorld.mRendering != nullptr)
                        if (auto* animation
                            = dynamic_cast<MWRender::ESM4EquipmentAnimation*>(mWorld.mRendering->getAnimation(actor)))
                            animation->refreshEquipment();
                }
            }
            trace(name + " owner=" + owner.serialize() + " item=" + item->serialize()
                + " changed=" + (changed ? "true" : "false"));
            return std::int64_t(changed);
        }

        if (name == "createfullactorcopy")
        {
            const auto base = mWorld.getOblivionReferenceBaseKey(objectKey());
            const auto source = objectPtr();
            if (!base || source.isEmpty() || !source.getClass().isActor())
                return std::int64_t(0);
            return ObScript::ReferenceValue{mWorld.placeOblivionActorAt(source, *base, true), {}};
        }
        if (name == "placeatme")
        {
            const auto base = keyFromValue(argument(0));
            const auto count = arguments.size() > 1 ? ObScript::asInteger(argument(1)) : 1;
            const auto distance = arguments.size() > 2 ? ObScript::asNumber(argument(2)) : 0.0;
            const auto direction = arguments.size() > 3 ? ObScript::asInteger(argument(3)) : 0;
            if (!base || arguments.size() > 4 || count > std::numeric_limits<std::int32_t>::max()
                || !std::isfinite(distance) || distance < 0 || distance > std::numeric_limits<float>::max()
                || direction < 0 || direction > 3)
                throw ObScript::RuntimeError("OBSV109", "Invalid native PlaceAtMe reference or offset", name);
            if (count <= 0)
                return ObScript::ReferenceValue{};
            const Ptr anchor = objectPtr();
            if (anchor.isEmpty())
                throw ObScript::RuntimeError("OBSV109", "Native PlaceAtMe has no anchor reference", name);
            const auto origin = anchor.getRefData().getPosition();
            // Front, back, left, and right are relative to the marker's heading.
            const std::array angles{0.0, osg::PI, -osg::PI_2, osg::PI_2};
            const double angle = origin.rot[2] + angles[static_cast<std::size_t>(direction)];
            const double sine = std::sin(angle);
            const double cosine = std::cos(angle);
            // Give actors in a grouped placement room to start moving.
            constexpr std::array<std::array<int, 2>, 9> positions{{
                {0, 0}, {-48, 0}, {48, 0}, {0, 48}, {0, -48},
                {-48, 48}, {48, 48}, {-48, -48}, {48, -48},
            }};
            ESM::FormKey result;
            for (std::int64_t index = 0; index < count; ++index)
            {
                if (distance == 0)
                {
                    if (const auto item = mWorld.placeOblivionItemAt(anchor, *base))
                    {
                        result = *item;
                        continue;
                    }
                }
                auto position = origin;
                const auto [side, forward] = positions[static_cast<std::size_t>(index) % positions.size()];
                position.pos[0] += static_cast<float>(sine * (distance + forward) + cosine * side);
                position.pos[1] += static_cast<float>(cosine * (distance + forward) - sine * side);
                if (distance == 0 && index == 0)
                    result = mWorld.placeOblivionActorAt(anchor, *base);
                else
                    result = mWorld.placeOblivionActorAt(anchor, *base, false, position);
                if (result.isNull())
                    break;
            }
            return ObScript::ReferenceValue{result, {}};
        }
        if (name == "moveto" || name == "movetomarker")
        {
            const Ptr ptr = objectPtr();
            const std::size_t markerArg = 0;
            const auto markerKey = keyFromValue(argument(markerArg));
            const Ptr marker = markerKey ? ptrFor(*markerKey) : Ptr{};
            if (!ptr.isEmpty() && !marker.isEmpty())
            {
                const auto position = marker.getRefData().getPosition();
                auto destination = position.asVec3();
                for (std::size_t axis = 0; axis < 3 && axis + 1 < arguments.size(); ++axis)
                    destination[axis] += static_cast<float>(ObScript::asNumber(argument(axis + 1)));
                const bool changedCell = ptr.getCell() != marker.getCell();
                const Ptr moved = mWorld.moveObject(ptr, marker.getCell(), destination, true, true);
                mWorld.rotateObject(moved, osg::Vec3f(position.rot[0], position.rot[1], position.rot[2]));
                if (auto* ai = oblivionAi())
                {
                    ai->onExternalPlacement(moved);
                    // A cross-cell arrival can select a greeting before the
                    // actor resumes a travel package from the previous cell.
                    if (changedCell && moved != mWorld.getPlayerPtr() && ai->handles(moved))
                        ai->evaluatePackage(moved);
                }
                trace("moveto ref=" + objectKey().serialize() + " marker=" + markerKey->serialize());
            }
            return std::int64_t(0);
        }
        if (name == "getdistance")
        {
            const Ptr left = objectPtr();
            const std::size_t rightArg = 0;
            const auto rightKey = keyFromValue(argument(rightArg));
            const Ptr right = rightKey ? ptrFor(*rightKey) : Ptr{};
            if (const auto* ai = oblivionAi())
                return double(ai->referenceDistance(left, right));
            if (left.isEmpty() || right.isEmpty() || !left.isInCell() || !right.isInCell()
                || left.getCell()->getCell()->getWorldSpace() != right.getCell()->getCell()->getWorldSpace())
                return double(std::numeric_limits<float>::max());
            return double((left.getRefData().getPosition().asVec3()
                - right.getRefData().getPosition().asVec3()).length());
        }
        if (name == "getinworldspace")
        {
            const Ptr subject = objectPtr();
            const auto key = keyFromValue(argument(0));
            const auto worldspace = key ? mResolver.toFormId(*key) : std::nullopt;
            return std::int64_t(worldspace && !subject.isEmpty() && subject.isInCell() && subject.getCell()->isExterior()
                && subject.getCell()->getCell()->getWorldSpace() == ESM::RefId(*worldspace));
        }
        if (name == "isplayerslastriddenhorse")
        {
            const auto* ai = oblivionAi();
            return std::int64_t(ai && ai->isPlayersLastRiddenHorse(objectKey()));
        }
        if (name == "getincell")
        {
            const auto cellKey = keyFromValue(argument(0));
            if (!cellKey)
                return std::int64_t(0);
            const auto key = objectKey();
            if (const auto* ai = oblivionAi(); ai && ai->state(key))
                return std::int64_t(ai->referenceInCell(key, *cellKey));
            const Ptr left = objectPtr();
            if (left.isEmpty() || !left.isInCell())
                return std::int64_t(0);
            const ESM::FormId* cellId = left.getCell()->getCell()->getId().getIf<ESM::FormId>();
            return std::int64_t(cellId != nullptr
                && ESM4::cellConditionMatches(mStore.get<ESM4::Cell>().search(ESM::RefId(*cellId)),
                    mStore.get<ESM4::Cell>().search(*cellKey)));
        }
        if (name == "setcellpublicflag")
        {
            const auto cell = keyFromValue(argument(0));
            const bool flag = boundedCount(argument(1)) > 0;
            if (!cell || !mWorld.setOblivionCellPublicFlag(*cell, flag))
                throw ObScript::RuntimeError("OBSV117", "SetCellPublicFlag requires a resolved cell", name);
            trace("setcellpublicflag cell=" + cell->serialize() + " public=" + std::to_string(flag));
            return std::int64_t(0);
        }
        if (name == "setcellownership")
        {
            const auto cell = keyFromValue(argument(0));
            const auto requestedOwner = argument(1);
            const bool defaultOwner = arguments.size() < 2 || requestedOwner == ObScript::Value(std::int64_t(0))
                || requestedOwner == ObScript::Value(0.0);
            const auto owner = defaultOwner
                ? mWorld.getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1))
                : keyFromValue(requestedOwner);
            if (arguments.size() > 2 || !cell || !owner || !mWorld.setOblivionCellOwner(*cell, *owner))
                throw ObScript::RuntimeError("OBSV117", "SetCellOwnership requires a cell and optional NPC/faction owner", name);
            trace("setcellownership cell=" + cell->serialize() + " owner=" + owner->serialize());
            return std::int64_t(0);
        }
        if (name == "resetinterior")
        {
            const auto cell = keyFromValue(argument(0));
            if (arguments.size() != 1 || !cell || !mWorld.requestOblivionInteriorReset(*cell))
                throw ObScript::RuntimeError("OBSV117", "ResetInterior requires an interior cell", name);
            trace("resetinterior cell=" + cell->serialize());
            return std::int64_t(0);
        }
        if (name == "isindangerouswater")
            return std::int64_t(oblivionActorInDangerousWater(mWorld, objectPtr()));
        if (name == "getinsamecell")
        {
            const Ptr left = objectPtr();
            const auto rightKey = keyFromValue(argument(0));
            const Ptr right = rightKey ? ptrFor(*rightKey) : Ptr{};
            return std::int64_t(!left.isEmpty() && !right.isEmpty() && left.getCell() == right.getCell());
        }

        if (name == "isowner")
        {
            const auto requestedOwner = argument(0);
            const bool defaultOwner = arguments.empty() || requestedOwner == ObScript::Value(std::int64_t(0))
                || requestedOwner == ObScript::Value(0.0);
            const auto owner = defaultOwner
                ? mWorld.getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1))
                : keyFromValue(requestedOwner);
            if (!owner || owner->isNull())
                return std::int64_t(0);

            // Oblivion compares the reference's explicit owner form, including
            // faction ownership on obelisks. Cell ownership and faction rank
            // are irrelevant to this query.
            const auto ownerId = mResolver.toFormId(*owner);
            if (!ownerId || !ownerId->hasContentFile())
                return std::int64_t(0);
            const auto reference = objectKey();
            if (const Ptr ptr = ptrFor(reference); !ptr.isEmpty())
                return std::int64_t(ptr.getCellRef().getOwner() == ESM::RefId(*ownerId));
            if (const auto* saved = std::as_const(*this).referenceState(reference))
                return std::int64_t(saved->mOwner == owner);
            const auto* placed = mStore.search<ESM4::Reference>(reference);
            return std::int64_t(placed && placed->mOwner == *ownerId);
        }
        if (name == "clearownership")
        {
            const auto reference = objectKey();
            const Ptr ptr = objectPtr();
            auto* saved = referenceState(reference);
            if (!ptr.isEmpty())
            {
                auto& ref = ptr.getCellRef();
                ref.setOwner({});
                if (ref.getNativeOwnershipRank())
                    ref.setNativeOwnershipRank(std::nullopt);
                ref.setNativeOwnershipGlobal({});
            }
            if (saved)
            {
                saved->mOwner.reset();
                saved->mOwnershipRank.reset();
                saved->mOwnershipGlobal = {};
                if (context.mUnit.mOwner == sObeliskScript)
                    saved->mCustomState[std::string(sObeliskOwnershipCleared)] = true;
            }
            trace("clearownership ref=" + reference.serialize()
                + " applied=" + (!ptr.isEmpty() || saved ? "true" : "false"));
            return std::int64_t(0);
        }
        if (name == "setownership")
        {
            if (arguments.size() > 1)
                throw ObScript::RuntimeError("OBSV117", "SetOwnership accepts one optional NPC/faction owner", name);
            const ObScript::Value requestedOwner = argument(0);
            const auto* integer = std::get_if<std::int64_t>(&requestedOwner);
            const auto* number = std::get_if<double>(&requestedOwner);
            const bool defaultOwner = arguments.empty() || (integer && *integer == 0) || (number && *number == 0);
            std::optional<ESM::FormKey> owner;
            if (defaultOwner)
                owner = mWorld.getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1));
            else
                owner = keyFromValue(requestedOwner);
            const auto* npc = owner ? mStore.search<ESM4::Npc>(*owner) : nullptr;
            const auto* faction = owner ? mStore.search<ESM4::Faction>(*owner) : nullptr;
            const auto ownerId = owner ? mResolver.toFormId(*owner) : std::nullopt;
            if (!ownerId || !ownerId->hasContentFile()
                || ((!npc || (npc->mFlags & ESM4::Rec_Deleted))
                    && (!faction || (faction->mFlags & ESM4::Rec_Deleted))))
                throw ObScript::RuntimeError("OBSV117", "SetOwnership requires a resolved NPC/faction base", name);
            const auto reference = objectKey();
            const Ptr ptr = objectPtr();
            auto* saved = referenceState(reference);
            if (!ptr.isEmpty()) ptr.getCellRef().setOwner(ESM::RefId(*ownerId));
            if (saved) saved->mOwner = *owner;
            trace("setownership ref=" + reference.serialize() + " owner=" + owner->serialize()
                + " applied=" + (!ptr.isEmpty() || saved ? "true" : "false"));
            return std::int64_t(0);
        }
        if (name == "lock" || name == "unlock")
        {
            const Ptr ptr = objectPtr();
            if (!ptr.isEmpty())
            {
                if (name == "unlock") ptr.getCellRef().unlock();
                else ptr.getCellRef().lock(arguments.empty() ? 0 : boundedCount(arguments.back()));
                if (auto* saved = referenceState(objectKey()))
                {
                    saved->mLockLevel = ptr.getCellRef().getLockLevel();
                    saved->mCustomState["locked"] = ptr.getCellRef().isLocked();
                }
            }
            return std::int64_t(0);
        }
        if (name == "getlocked" || name == "getlocklevel")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty())
                return std::int64_t(0);
            return name == "getlocked" ? ObScript::Value(std::int64_t(ptr.getCellRef().isLocked()))
                                        : ObScript::Value(std::int64_t(ptr.getCellRef().getLockLevel()));
        }
        if (name == "getdefaultopen" || name == "setdoordefaultopen")
        {
            const auto key = objectKey();
            const auto* ref = mStore.search<ESM4::Reference>(key);
            if (!ref || !mStore.get<ESM4::Door>().search(ref->mBaseObj))
                throw ObScript::RuntimeError("OBSV110", "Door default requires a native TES4 door", name);
            if (name == "setdoordefaultopen")
            {
                if (auto* saved = referenceState(key))
                    saved->mCustomState["obscript.door_default_open"] = ObScript::asBoolean(argument(0));
                return std::int64_t(0);
            }
            if (const auto* saved = std::as_const(*this).referenceState(key))
                if (const auto it = saved->mCustomState.find("obscript.door_default_open"); it != saved->mCustomState.end())
                    if (const auto* value = std::get_if<bool>(&it->second))
                        return std::int64_t(*value);
            return std::int64_t(ref->mOpenByDefault);
        }
        if (name == "getopenstate")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty() || ptr.getClass().getType() != ESM::REC_DOOR4)
                return std::int64_t(0);
            if (const auto animated = oblivionAnimatedDoorState(mWorld, ptr)) return std::int64_t(*animated);
            return std::int64_t(MWMechanics::oblivionDoorOpenState(ptr.getClass().getDoorState(ptr),
                ptr.getRefData().getPosition().rot[2], ptr.getCellRef().getPosition().rot[2]));
        }
        if (name == "setopenstate")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty() || ptr.getClass().getType() != ESM::REC_DOOR4)
                throw ObScript::RuntimeError("OBSV110", "SetOpenState requires a native TES4 door", name);
            const auto requested = ObScript::asInteger(argument(0));
            const auto transition = MWMechanics::oblivionDoorTransition(requested);
            const int current = oblivionAnimatedDoorState(mWorld, ptr).value_or(
                MWMechanics::oblivionDoorOpenState(ptr.getClass().getDoorState(ptr),
                    ptr.getRefData().getPosition().rot[2], ptr.getCellRef().getPosition().rot[2]));
            if ((requested == 0 && current != 3 && current != 4)
                || (requested != 0 && current != 1 && current != 2))
                mWorld.activateDoor(ptr, transition);
            trace(name + " ref=" + objectKey().serialize() + " state=" + std::to_string(requested));
            return std::int64_t(0);
        }
        if (name == "getpos" || name == "getangle" || name == "getscale")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty()) return double(0);
            if (name == "getscale") return double(ptr.getCellRef().getScale());
            const std::string axis = lower(ObScript::valueString(argument(0)));
            const int index = axis == "y" ? 1 : axis == "z" ? 2 : 0;
            return double(name == "getpos" ? ptr.getRefData().getPosition().pos[index]
                                            : ptr.getRefData().getPosition().rot[index] * 180.0 / osg::PI);
        }
        if (name == "setpos" || name == "setangle" || name == "setscale" || name == "rotate")
        {
            const Ptr ptr = objectPtr();
            if (ptr.isEmpty()) return std::int64_t(0);
            if (name == "setscale")
                mWorld.scaleObject(ptr,
                    ESM4::scriptReferenceScale(static_cast<float>(ObScript::asNumber(argument(0)))), true);
            else
            {
                const std::string axis = lower(ObScript::valueString(argument(0)));
                const int index = axis == "y" ? 1 : axis == "z" ? 2 : 0;
                if (name == "setpos")
                {
                    osg::Vec3f position = ptr.getRefData().getPosition().asVec3();
                    position[index] = static_cast<float>(ObScript::asNumber(argument(1)));
                    mWorld.moveObject(ptr, position);
                }
                else
                {
                    const float* currentRotation = ptr.getRefData().getPosition().rot;
                    osg::Vec3f rotation(currentRotation[0], currentRotation[1], currentRotation[2]);
                    if (name == "rotate")
                    {
                        const auto speed = ObScript::asInteger(argument(1));
                        if ((axis != "x" && axis != "y" && axis != "z")
                            || speed < std::numeric_limits<std::int32_t>::min()
                            || speed > std::numeric_limits<std::int32_t>::max())
                            throw ObScript::RuntimeError("OBSV110", "Rotate requires an axis and signed int32 speed", name);
                        if (!ptr.getRefData().getBaseNode())
                            return std::int64_t(0);
                        rotation[index] = ESM4::advanceScriptReferenceAngle(
                            rotation[index], static_cast<std::int32_t>(speed), context.mSecondsPassed);
                    }
                    else
                        rotation[index] = static_cast<float>(ObScript::asNumber(argument(1)) * osg::PI / 180.0);
                    // Native Rotate and SetAngle rebuild the reference matrix through
                    // 4D7AF0, using the direct Z/Y/X order.
                    mWorld.rotateObject(ptr, rotation, MWBase::RotationFlag_none);
                }
            }
            return std::int64_t(0);
        }

        if (name == "setquestobject")
        {
            const auto base = keyFromValue(argument(0));
            const bool flag = ObScript::asInteger(argument(1)) > 0;
            if (base && mWorld.setOblivionQuestItem(*base, flag))
                trace("setquestobject base=" + base->serialize() + " flag=" + (flag ? "1" : "0"));
            else
                trace("deferred command=setquestobject unit=" + context.mUnit.serialize());
            return std::int64_t(0);
        }
        if (name == "isessential")
        {
            const auto actor = ptrFor(objectKey());
            return std::int64_t(!actor.isEmpty() && actor.getClass().isActor() && actor.getClass().isEssential(actor));
        }
        if (name == "setessential")
        {
            if (arguments.size() != 2)
                throw ObScript::RuntimeError("OBSV117", "SetEssential requires a base and flag", name);
            const auto base = keyFromValue(argument(0));
            const auto value = ObScript::asInteger(argument(1));
            if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "SetEssential requires an int32 flag", name);
            const bool essential = value > 0;
            const bool applied = base && mWorld.setOblivionEssential(*base, essential);
            trace("setessential base=" + (base ? base->serialize() : "null")
                + " value=" + (essential ? "1" : "0") + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(0);
        }

        if (name == "setalert" || name == "getisalerted")
        {
            const bool write = name == "setalert";
            if (arguments.size() != (write ? 1u : 0u))
                throw ObScript::RuntimeError("OBSV117", "Invalid native alert argument count", name);
            const auto key = objectKey();
            if (!write) return std::int64_t(mWorld.getOblivionAlerted(key));
            const auto value = ObScript::asInteger(argument(0));
            if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "SetAlert requires an int32 value", name);
            const bool applied = mWorld.setOblivionAlerted(key, static_cast<std::int32_t>(value));
            const auto id = mResolver.toFormId(key);
            const auto actor = id ? mWorld.mWorldModel.getPtr(*id) : Ptr{};
            if (applied && !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4 && actor != mWorld.getPlayerPtr()
                && actor.getRefData().getBaseNode() && !mWorld.hasOblivionCombatController(key).value_or(false))
            {
                auto& stats = actor.getClass().getCreatureStats(actor);
                if (value > 0 && stats.getDrawState() == MWMechanics::DrawState::Nothing
                    && !stats.isDead() && !stats.getKnockedDown() && !stats.isParalyzed())
                {
                    auto& inv = actor.getClass().getInventoryStore(actor);
                    if (inv.getSlot(InventoryStore::Slot_CarriedRight) == inv.end())
                    {
                        const auto weapon = MWMechanics::selectOblivionDisarmReplacement(mWorld, actor, {});
                        if (!weapon.isEmpty())
                        {
                            const auto native = OblivionProfileServices::nativeItemId(mStore, weapon.getCellRef().getRefId());
                            if (const auto* form = native.getIf<ESM::FormId>())
                                mWorld.oblivionEquipActorItem(actor, mResolver.toFormKey(*form), true);
                        }
                    }
                    if (inv.getSlot(InventoryStore::Slot_CarriedRight) != inv.end())
                    {
                        referenceState(key)->mCustomState["obscript.alert_drew_weapon"] = true;
                        stats.setDrawState(MWMechanics::DrawState::Weapon);
                    }
                }
                else if (value <= 0)
                {
                    if (auto* state = mWorld.findOblivionSavedReference(key);
                        state && state->mCustomState.erase("obscript.alert_drew_weapon")
                        && stats.getDrawState() == MWMechanics::DrawState::Weapon)
                        stats.setDrawState(MWMechanics::DrawState::Nothing);
                }
            }
            trace("setalert ref=" + key.serialize() + " value=" + std::to_string(value)
                + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(0);
        }

        if (name == "setfactionreaction" || name == "modfactionreaction" || name == "getfactionreaction")
        {
            const bool modify = name == "modfactionreaction";
            const bool write = name != "getfactionreaction";
            if (arguments.size() != (write ? 3u : 2u))
                throw ObScript::RuntimeError("OBSV117", "Invalid faction reaction argument count", name);
            const auto from = keyFromValue(argument(0));
            const auto to = keyFromValue(argument(1));
            if (!from || !to) return std::int64_t(0);
            if (!write) return std::int64_t(mWorld.getOblivionFactionReaction(*from, *to).value_or(0));
            auto value = ObScript::asInteger(argument(2));
            if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "Faction reaction requires an int32 value", name);
            std::string change;
            if (modify)
            {
                // Read the current directed override, falling back to winning
                // content. Repeated modifications accumulate in the same
                // saved owner used by SetFactionReaction and disposition.
                const auto current = mWorld.getOblivionFactionReaction(*from, *to);
                if (!current) return std::int64_t(0);
                change = " delta=" + std::to_string(value) + " previous=" + std::to_string(*current);
                value += *current;
                if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
                    throw ObScript::RuntimeError("OBSV117", "Modified faction reaction exceeds int32", name);
            }
            if (mWorld.setOblivionFactionReaction(*from, *to, static_cast<std::int32_t>(value)))
                trace(name + " from=" + from->serialize() + " to=" + to->serialize() + change
                    + " value=" + std::to_string(value));
            return std::int64_t(0);
        }

        if (name == "moddisposition")
        {
            if (arguments.size() < 2) return std::int64_t(0);
            const auto other = keyFromValue(argument(0));
            if (!other) return std::int64_t(0);
            const auto delta = ObScript::asInteger(argument(1));
            if (delta < std::numeric_limits<std::int32_t>::min() || delta > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "ModDisposition requires an int32 delta", name);
            if (!isDispositionActor(objectKey()) || !isDispositionActor(*other)) return std::int64_t(0);
            ensureScriptActorValues(objectKey());
            ensureScriptActorValues(*other);
            const auto value = mWorld.modifyOblivionDisposition(objectKey(), *other, static_cast<std::int32_t>(delta));
            if (!value)
                throw ObScript::RuntimeError("OBSV117", "Native disposition inputs are not ready", name);
            return std::int64_t(*value);
        }

        if (name == "getfriendhit")
        {
            const auto other = keyFromValue(argument(0));
            return std::int64_t(other ? mWorld.getOblivionFriendHit(objectKey(), *other).value_or(0) : 0);
        }

        if (name == "getdisposition")
        {
            const auto other = keyFromValue(argument(0));
            if (!other) return std::int64_t(0);
            if (!isDispositionActor(objectKey()) || !isDispositionActor(*other)) return std::int64_t(0);
            ensureScriptActorValues(objectKey());
            ensureScriptActorValues(*other);
            const auto value = mWorld.getOblivionScriptDisposition(objectKey(), *other);
            if (!value)
                throw ObScript::RuntimeError("OBSV117", "Native disposition inputs are not ready", name);
            return std::int64_t(*value);
        }

        if (name == "getiscreature" || name == "getisplayablerace" || name == "getisrace" || name == "getisclass")
        {
            const auto subject = objectKey();
            const auto actor = ptrFor(subject);
            const auto base = mWorld.getOblivionReferenceBaseKey(subject);
            if (name == "getiscreature")
                return std::int64_t(!actor.isEmpty() ? actor.getType() == ESM::REC_CREA4
                    : base && mStore.search<ESM4::Creature>(*base));
            const auto* ai = mWorld.getOblivionAiService();
            if (name == "getisclass")
            {
                const auto actorClass = keyFromValue(argument(0));
                return std::int64_t(ai && actorClass
                    && ai->matchesClass(actor, base.value_or(ESM::FormKey{}), *actorClass));
            }
            if (name == "getisrace")
            {
                const auto race = keyFromValue(argument(0));
                return std::int64_t(ai && race && ai->matchesRace(actor, base.value_or(ESM::FormKey{}), *race));
            }
            return std::int64_t(ai && ai->playableRace(actor, base.value_or(ESM::FormKey{})));
        }
        if (name == "getisid" || name == "getisreference")
        {
            const auto expected = keyFromValue(argument(0));
            const auto base = mWorld.getOblivionReferenceBaseKey(objectKey());
            if (!expected || !base)
                return std::int64_t(0);
            if (name == "getisid")
                return std::int64_t(!base->isNull() && *base == *expected);
            return std::int64_t(ESM4::runtimeReferenceKey(objectKey()) == ESM4::runtimeReferenceKey(*expected));
        }
        if (name == "getparentref")
        {
            const ESM::FormRecordMetadata* metadata = mStore.getFormKeyIndex().resolve(objectKey());
            return ObScript::ReferenceValue{
                metadata && metadata->mEnableParent ? *metadata->mEnableParent : ESM::FormKey{}, {} };
        }
        if (name == "getknockedstate")
            return std::int64_t(mWorld.getOblivionScriptKnockedState(objectKey()).value_or(0.0));
        if (name == "isleftup")
            return std::int64_t(mWorld.getOblivionScriptIsLeftUp(objectKey()).value_or(0.0));
        if (name == "isfacingup")
            return std::int64_t(mWorld.getOblivionScriptIsFacingUp(objectKey()).value_or(0.0));
        if (name == "isweaponout")
            return std::int64_t(mWorld.getOblivionScriptIsWeaponOut(objectKey()).value_or(0.0));
        if (name == "getweaponanimtype")
            return std::int64_t(mWorld.getOblivionScriptWeaponAnimationType(objectKey()).value_or(0.0));
        if (name == "gettalkedtopc")
        {
            return std::int64_t(isDispositionActor(objectKey()) && hasTalkedToPlayer(objectKey()));
        }
        if (name == "getarmorrating")
        {
            const Ptr actor = objectPtr();
            if (!actor.isEmpty() && actor.getClass().isActor())
                return double(actor.getClass().getArmorRating(actor, false));
            throw ObScript::RuntimeError("OBSV115", "GetArmorRating requires a resident actor", name);
        }
        if (name == "getdead")
        {
            if (const auto* combat = mWorld.getOblivionCombatService())
                if (const auto* life = combat->findActorLife(ESM4::runtimeReferenceKey(objectKey())))
                    return std::int64_t(life->mPhase == ESM4::ActorLifePhase::Dead);
            const ESM4::RuntimeReferenceState* state = referenceState(objectKey());
            if (state)
                if (const auto dead = state->mCustomState.find("obscript.dead"); dead != state->mCustomState.end())
                    return std::int64_t(std::get<bool>(dead->second));
            return std::int64_t(0);
        }
        if (name == "getdeadcount")
        {
            const auto base = keyFromValue(argument(0));
            if (!base)
                return std::int64_t(0);
            if (const auto* combat = mWorld.getOblivionCombatService())
                return std::int64_t(combat->getDeadCount(*base));
            return std::int64_t(0);
        }
        if (name == "kill" || name == "resurrect")
        {
            const auto nativeKey = ESM4::runtimeReferenceKey(objectKey());
            if (const auto* combat = mWorld.getOblivionCombatService(); combat
                && (combat->findActorValues(nativeKey) || combat->findActorLife(nativeKey)))
            {
                try
                {
                    if (name == "resurrect")
                    {
                        const bool preserve = !arguments.empty() && ObScript::asInteger(argument(0)) == 1;
                        if (!mWorld.resurrectOblivionActor(objectPtr(), preserve))
                            throw std::invalid_argument("native Resurrect requires an initialized actor");
                        trace("resurrect actor=" + nativeKey.serialize());
                        return std::int64_t(0);
                    }
                    ESM::FormKey killer;
                    if (!arguments.empty())
                    {
                        const auto source = keyFromValue(argument(0));
                        if (!source)
                            throw std::invalid_argument("native Kill requires an optional actor reference");
                        killer = ESM4::runtimeReferenceKey(*source);
                        if (!killer.isNull())
                        {
                            const Ptr sourceActor = ptrFor(killer);
                            if (sourceActor.isEmpty() || !sourceActor.getClass().isActor())
                                throw std::invalid_argument("native Kill source must be an actor");
                        }
                    }
                    if (!mWorld.killOblivionActor(objectPtr(), killer))
                        throw std::invalid_argument("native Kill requires a registered resident actor");
                    return std::int64_t(0);
                }
                catch (const std::exception& error)
                {
                    throw ObScript::RuntimeError("OBSV116", error.what(), name);
                }
            }
            if (ESM4::RuntimeReferenceState* state = referenceState(objectKey()))
                state->mCustomState["obscript.dead"] = name == "kill";
            if (name == "kill")
                dispatchObjectEvent(objectKey(), "ondeath", context.mSelf);
            return std::int64_t(0);
        }

        if (name == "evaluatepackage" || name == "evp")
        {
            const Ptr actor = objectPtr();
            if (oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV102", "EvaluatePackage requires a native TES4 actor", name);
            const bool evaluated = oblivionAi()->evaluatePackage(actor);
            trace(name + " actor=" + objectKey().serialize() + " evaluated="
                + (evaluated ? "true" : "false"));
            return std::int64_t(evaluated);
        }
        if (name == "addscriptpackage")
        {
            const Ptr actor = objectPtr();
            const auto package = keyFromValue(argument(0));
            if (!package)
                throw ObScript::RuntimeError("OBSV103", "AddScriptPackage requires a native PACK reference", name);
            if (oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV104", "AddScriptPackage requires a native TES4 actor", name);
            try
            {
                const bool added = oblivionAi()->addScriptPackage(actor, *package);
                trace(name + " actor=" + objectKey().serialize() + " package=" + package->serialize());
                return std::int64_t(added);
            }
            catch (const std::exception& error)
            {
                throw ObScript::RuntimeError("OBSV104", error.what(), name);
            }
        }
        if (name == "setcombatstyle")
        {
            const auto actor = objectKey();
            const auto base = mWorld.getOblivionReferenceBaseKey(actor);
            auto* combat = mWorld.getOblivionCombatService();
            if (!base || !combat)
                return std::int64_t(0);
            const auto* npc = mStore.search<ESM4::Npc>(*base);
            const auto* creature = mStore.search<ESM4::Creature>(*base);
            if (!npc && !creature)
                return std::int64_t(0);
            const auto requestedStyle = argument(0);
            auto style = keyFromValue(requestedStyle);
            if (const auto* value = std::get_if<std::int64_t>(&requestedStyle); value && *value == 0)
                style = ESM::FormKey{};
            if (!style)
                throw ObScript::RuntimeError("OBSV104", "SetCombatStyle requires a native CSTY reference", name);
            const auto kind = npc ? ESM4::ActorBaseKind::Npc : ESM4::ActorBaseKind::Creature;
            try
            {
                if (!mWorld.setOblivionCopiedActorCombatStyle(actor, *style))
                    combat->setBaseCombatStyle(*base, kind, *style, mStore);
            }
            catch (const std::exception& error)
            {
                throw ObScript::RuntimeError("OBSV104", error.what(), name);
            }
            trace("setcombatstyle actor=" + actor.serialize() + " base=" + base->serialize()
                + " style=" + style->serialize());
            return std::int64_t(0);
        }
        if (name == "wait" || name == "stopwaiting")
        {
            const Ptr actor = objectPtr();
            const auto package = keyFromValue(argument(0));
            if (!package || oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV104", "Wait/StopWaiting requires a native actor and PACK", name);
            const bool applied = oblivionAi()->setPackageWaiting(actor, *package, name == "wait");
            trace(name + " actor=" + objectKey().serialize() + " package=" + package->serialize()
                + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(applied);
        }
        if (name == "removescriptpackage")
        {
            const Ptr actor = objectPtr();
            if (oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV104", "RemoveScriptPackage requires a native TES4 actor", name);
            const bool removed = oblivionAi()->removeScriptPackage(actor);
            trace(name + " actor=" + objectKey().serialize() + " removed=" + (removed ? "true" : "false"));
            return std::int64_t(removed);
        }
        if (name == "forceflee")
        {
            const Ptr actor = objectPtr();
            const auto threat = keyFromValue(argument(0));
            if (!threat)
                throw ObScript::RuntimeError("OBSV105", "ForceFlee requires a threat reference", name);
            const float duration = arguments.size() > 1
                ? static_cast<float>(std::max(0.0, ObScript::asNumber(argument(1)))) : 1.f;
            if (oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV105", "ForceFlee requires a native TES4 actor", name);
            const bool applied = oblivionAi()->forceFlee(actor, *threat, duration);
            trace(name + " actor=" + objectKey().serialize() + " threat=" + threat->serialize()
                + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(applied);
        }
        if (name == "getnorumors")
            return std::int64_t(hasNoRumors(objectKey()));
        if (name == "setnorumors")
        {
            const auto key = ESM4::runtimeReferenceKey(objectKey());
            const auto base = mWorld.getOblivionReferenceBaseKey(key);
            const auto* npc = base ? mStore.search<ESM4::Npc>(*base) : nullptr;
            if (!npc) return std::int64_t(0);
            const bool value = ObScript::asInteger(argument(0)) != 0;
            const bool inherited = (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_NoRumors) != 0;
            if (key == ESM::FormKey::dynamic("player", 1))
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
                if (value == inherited) values.erase(NoRumorsKey);
                else values[NoRumorsKey] = value;
            }
            else if (auto* state = referenceState(key))
            {
                if (value == inherited) state->mCustomState.erase(NoRumorsKey);
                else state->mCustomState[NoRumorsKey] = value;
            }
            trace(name + " actor=" + key.serialize() + " value=" + (value ? "1" : "0"));
            return std::int64_t(0);
        }
        if (name == "getunconscious")
            return std::int64_t(isUnconscious(objectKey()));
        if (name == "getisghost")
            return std::int64_t(isGhost(objectKey()));
        if (name == "resetfalldamagetimer")
        {
            const Ptr actor = objectPtr();
            if (!actor.isEmpty() && actor.getClass().isActor() && mWorld.mPhysics && mWorld.mPhysics->getActor(actor))
            {
                // Clear the accumulated fall without ending the jump or changing velocity.
                const float height = actor.getClass().getCreatureStats(actor).land();
                trace("resetfalldamagetimer actor=" + objectKey().serialize() + " fall_height=" + std::to_string(height));
            }
            return std::int64_t(0);
        }
        if (name == "getforcerun" || name == "setforcerun" || name == "getforcesneak" || name == "setforcesneak")
        {
            const bool sneak = name == "getforcesneak" || name == "setforcesneak";
            const char* flag = sneak ? "obscript.force_sneak" : "obscript.force_run";
            const auto movement = sneak ? MWMechanics::CreatureStats::Flag_ForceSneak
                                        : MWMechanics::CreatureStats::Flag_ForceRun;
            const auto key = ESM4::runtimeReferenceKey(objectKey());
            if (name == "getforcerun" || name == "getforcesneak")
                return std::int64_t(actorFlag(key, flag));
            const char* error = sneak ? "SetForceSneak requires an int32 flag" : "SetForceRun requires an int32 flag";
            if (arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV117", error, name);
            const auto value = ObScript::asInteger(argument(0));
            if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", error, name);
            const bool forced = value != 0;
            const bool changed = !sneak || actorFlag(key, flag) != forced;
            if (key == ESM::FormKey::dynamic("player", 1))
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
                if (forced)
                    values[flag] = 1;
                else
                    values.erase(flag);
            }
            else
            {
                const auto base = mWorld.getOblivionReferenceBaseKey(key);
                if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base)))
                    return std::int64_t(0);
                auto* state = referenceState(key);
                if (!state)
                    return std::int64_t(0);
                if (forced)
                    state->mCustomState[flag] = true;
                else
                    state->mCustomState.erase(flag);
            }
            if (const auto actor = ptrFor(key); !actor.isEmpty())
                actor.getClass().getCreatureStats(actor).setMovementFlag(movement, forced);
            if (changed)
                trace(name + " actor=" + key.serialize() + " value=" + (forced ? "true" : "false"));
            return std::int64_t(1);
        }
        if (name == "setactoralpha" || name == "saa")
        {
            if (arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV115", "SetActorAlpha requires one opacity", name);
            const double argumentValue = ObScript::asNumber(argument(0));
            if (!std::isfinite(argumentValue))
                throw ObScript::RuntimeError("OBSV115", "SetActorAlpha requires a finite opacity", name);
            // Original 0050D680 clamps opacity before sending it to the actor's process.
            const double alpha = std::clamp(argumentValue, 0., 1.);
            const auto key = ESM4::runtimeReferenceKey(objectKey());
            const auto actor = key.isNull() ? mWorld.getPlayerPtr() : ptrFor(key);
            if (actor.isEmpty() || !actor.getClass().isActor())
                return std::int64_t(0);
            if (actor == mWorld.getPlayerPtr())
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState
                        = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                mWorld.mOblivionRuntimeState->mPlayer.mActorValues[ActorAlphaKey] = alpha;
            }
            else if (auto* state = referenceState(key))
                state->mCustomState[ActorAlphaKey] = alpha;
            trace("setactoralpha actor=" + keyFor(actor).serialize() + " value=" + std::to_string(alpha));
            return std::int64_t(0);
        }
        if (name == "setactorsai")
        {
            const auto key = objectKey();
            const auto base = mWorld.getOblivionReferenceBaseKey(key);
            if (base && (mStore.search<ESM4::Npc>(*base) || mStore.search<ESM4::Creature>(*base)))
                if (auto* state = referenceState(key))
                {
                    // The original 0x506de0 stores the enable byte directly on the actor.
                    const bool enabled = ObScript::asInteger(argument(0)) != 0;
                    if (enabled)
                        state->mCustomState.erase(ActorAiDisabledKey);
                    else
                        state->mCustomState[ActorAiDisabledKey] = true;
                    trace("setactorsai actor=" + key.serialize() + " enabled=" + std::to_string(enabled));
                }
            return std::int64_t(0);
        }
        if (name == "setunconscious" || name == "setghost")
        {
            const char* flag = name == "setghost" ? "obscript.ghost" : "obscript.unconscious";
            const auto key = objectKey();
            const bool value = ObScript::asInteger(argument(0)) != 0;
            if (key == ESM::FormKey::dynamic("player", 1))
            {
                if (!mWorld.mOblivionRuntimeState)
                    mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
                mWorld.mOblivionRuntimeState->mPlayer.mActorValues[flag] = value;
            }
            else if (const auto base = mWorld.getOblivionReferenceBaseKey(key);
                base && (mStore.search<ESM4::Npc>(*base) || mStore.search<ESM4::Creature>(*base)))
            {
                if (auto* state = referenceState(key))
                    state->mCustomState[flag] = value;
            }
            trace(name + " actor=" + key.serialize() + " value=" + (value ? "true" : "false"));
            return std::int64_t(0);
        }
        if (name == "getrestrained")
        {
            const auto* ai = oblivionAi();
            const auto* state = ai ? ai->state(ESM4::runtimeReferenceKey(objectKey())) : nullptr;
            return std::int64_t(state && state->mRestrained);
        }
        if (name == "setrestrained")
        {
            const Ptr actor = objectPtr();
            const bool restrained = ObScript::asInteger(argument(0)) != 0;
            if (oblivionAi() == nullptr || actor.isEmpty() || !oblivionAi()->handles(actor))
                throw ObScript::RuntimeError("OBSV108", "SetRestrained requires a native TES4 actor", name);
            const bool applied = oblivionAi()->setRestrained(actor, restrained);
            trace(name + " actor=" + objectKey().serialize() + " value=" + (restrained ? "true" : "false")
                + " applied=" + (applied ? "true" : "false"));
            return std::int64_t(applied);
        }
        if (name == "pathpointenable" || name == "pathpointdisable")
        {
            const bool enabled = name == "pathpointenable";
            ESM::FormKey pathgrid;
            std::size_t nodeArgument = 0;
            const auto firstKey = keyFromValue(argument(0));
            if (firstKey && mStore.search<ESM4::Pathgrid>(*firstKey) != nullptr)
            {
                pathgrid = *firstKey;
                nodeArgument = 1;
            }
            else if (target)
            {
                const ESM::FormKey explicitKey = objectKey();
                if (mStore.search<ESM4::Pathgrid>(explicitKey) != nullptr)
                    pathgrid = explicitKey;
            }
            if (pathgrid.isNull())
            {
                const Ptr actor = objectPtr();
                if (!actor.isEmpty() && actor.isInCell())
                    if (const ESM::FormId* id = actor.getCell()->getCell()->getId().getIf<ESM::FormId>())
                        if (const ESM4::PathgridGraph* graph
                            = mStore.getOblivionPathgridService().graphForCell(mResolver.toFormKey(*id)))
                            pathgrid = graph->pathgridKey();
            }
            if (pathgrid.isNull() || nodeArgument >= arguments.size() || !ObScript::isNumeric(argument(nodeArgument)))
                throw ObScript::RuntimeError("OBSV106", "PathPoint command requires a valid graph and node", name);
            const std::int64_t node = ObScript::asInteger(argument(nodeArgument));
            if (node < 0 || static_cast<std::uint64_t>(node) > std::numeric_limits<std::uint32_t>::max())
                throw ObScript::RuntimeError("OBSV106", "PathPoint node is outside the native range", name);
            if (oblivionAi() == nullptr)
                throw ObScript::RuntimeError("OBSV107", "PathPoint command has no native TES4 AI service", name);
            try
            {
                const bool changed = oblivionAi()->setPathPoint(pathgrid, static_cast<std::uint32_t>(node), enabled);
                trace(name + " pathgrid=" + pathgrid.serialize() + " node=" + std::to_string(node)
                    + " changed=" + (changed ? "true" : "false"));
                return std::int64_t(changed);
            }
            catch (const std::exception& error)
            {
                throw ObScript::RuntimeError("OBSV107", error.what(), name);
            }
        }

        if (name == "getcurrentaipackage")
        {
            const auto actor = objectKey();
            const auto* ai = oblivionAi();
            const auto* state = ai ? ai->state(actor) : nullptr;
            return std::int64_t(ESM4::nativeRuntimeCurrentAiPackage(
                state ? state->mPackageType : ESM4::AIPackageType::Unknown,
                mWorld.hasOblivionBaseCombatPackage(actor).value_or(false)));
        }
        if (name == "getiscurrentpackage")
        {
            const Ptr actor = objectPtr();
            const auto package = keyFromValue(argument(0));
            return std::int64_t(package && oblivionAi() != nullptr && !actor.isEmpty()
                && oblivionAi()->handles(actor) && oblivionAi()->isCurrentPackage(actor, *package));
        }
        if (name == "getcurrentaiprocedure")
        {
            if (mWorld.hasOblivionBaseCombatPackage(objectKey()).value_or(false)) return std::int64_t(13);
            const Ptr actor = objectPtr();
            if (oblivionAi() != nullptr && !actor.isEmpty() && oblivionAi()->handles(actor))
                return std::int64_t(static_cast<std::uint16_t>(oblivionAi()->currentProcedure(actor)));
            return std::int64_t(0);
        }
        if (name == "isactordetected")
        {
            const Ptr subject = objectPtr();
            auto* ai = oblivionAi();
            if (!ai || subject.isEmpty() || !subject.isInCell() || !subject.getClass().isActor())
                return std::int64_t(0);

            // The native command asks whether any nearby NPC has seen the subject.
            // GetDetected separately tests the signed awareness score.
            std::vector<Ptr> observers;
            MWBase::Environment::get().getMechanicsManager()->getActorsInRange(subject.getRefData().getPosition().asVec3(),
                static_cast<float>(Settings::game().mActorsProcessingRange), observers);
            return std::int64_t(std::ranges::any_of(observers, [&](const Ptr& observer) {
                if (observer == subject || observer.getType() != ESM::REC_NPC_4 || !observer.isInCell()
                    || !observer.getRefData().isEnabled() || observer.getClass().getCreatureStats(observer).isDead()
                    || isUnconscious(keyFor(observer)))
                    return false;
                if (observer.getCell() != subject.getCell()
                    && (!observer.getCell()->isExterior() || !subject.getCell()->isExterior()
                        || observer.getCell()->getCell()->getWorldSpace() != subject.getCell()->getCell()->getWorldSpace()))
                    return false;
                return ai->detection(observer, subject).mDetected;
            }));
        }
        if (name == "getlos" || name == "getlineofsight" || name == "getdetected"
            || name == "getdetectionlevel")
        {
            const Ptr observer = objectPtr();
            const auto targetKey = keyFromValue(argument(0));
            const Ptr detected = targetKey ? ptrFor(*targetKey) : Ptr{};
            if (observer.isEmpty() || detected.isEmpty())
                return name == "getdetectionlevel" ? ObScript::Value(double(0)) : ObScript::Value(std::int64_t(0));
            if (oblivionAi() != nullptr && oblivionAi()->handles(observer))
            {
                if (name == "getlos" || name == "getlineofsight")
                    return std::int64_t(MWMechanics::oblivionScriptLineOfSight(mWorld, observer, detected));
                const ESM4::DetectionResult result = oblivionAi()->detection(observer, detected);
                return name == "getdetectionlevel" ? ObScript::Value(result.mLevel)
                                                      : ObScript::Value(std::int64_t(ESM4::nativeGetDetected(result)));
            }
            if (name == "getlos" || name == "getlineofsight")
                return std::int64_t(mWorld.getLOS(observer, detected));
            const bool visible = mWorld.getLOS(observer, detected)
                && MWBase::Environment::get().getMechanicsManager()->awarenessCheck(detected, observer);
            return name == "getdetectionlevel" ? ObScript::Value(visible ? 100.0 : 0.0)
                                                  : ObScript::Value(std::int64_t(visible));
        }

        if (name == "startcombat" || name == "stopcombat"
            || name == "stopcombatalarmonactor" || name == "scaonactor")
        {
            try
            {
                const bool start = name == "startcombat";
                if (arguments.size() != (start ? 1u : 0u))
                    throw std::invalid_argument("native combat command has invalid argument count");
                auto* combat = mWorld.getOblivionCombatService();
                const auto requireActor = [&](const ESM::FormKey& reference) -> std::optional<ESM::FormKey> {
                    const Ptr actor = ptrFor(reference);
                    const auto key = ESM4::runtimeReferenceKey(reference);
                    if (!combat || actor.isEmpty() || !actor.getClass().isActor()
                        || (actor != mWorld.getPlayerPtr()
                            && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
                        || !combat->findActorValues(key) || !combat->findActorLife(key))
                    {
                        // StartCombat returns successfully if an actor has no
                        // process (original 514700..514710). Xedilian calls it
                        // before the swarm's own scripts enable the targets.
                        if (start && combat && mWorld.getOblivionReferenceEnabled(key, referenceQueryIndex()) == false)
                        {
                            const auto base = mWorld.getOblivionReferenceBaseKey(key);
                            if (base && (mStore.search<ESM4::Npc>(*base) || mStore.search<ESM4::Creature>(*base)))
                                return std::nullopt;
                        }
                        throw std::invalid_argument("native combat command requires an initialized resident actor");
                    }
                    return key;
                };
                const auto actor = requireActor(objectKey());
                if (start)
                {
                    const auto targetKey = keyFromValue(argument(0));
                    if (!targetKey)
                        throw std::invalid_argument("StartCombat requires an actor reference");
                    const auto opponent = requireActor(*targetKey);
                    if (!actor || !opponent)
                    {
                        trace(name + " actor=" + objectKey().serialize() + " target=" + targetKey->serialize()
                            + " applied=false");
                        return std::int64_t(0);
                    }
                    mWorld.executeOblivionStartCombat(ptrFor(*actor), ptrFor(*opponent));
                }
                else if (name == "stopcombatalarmonactor" || name == "scaonactor")
                    mWorld.executeOblivionStopCombatAlarmOnActor(ptrFor(*actor));
                else
                {
                    // The native command uses actor +334(true), whose Player
                    // implementation is false. It does not use IsInCombat's
                    // special Player-list query and is a no-op out of combat.
                    mWorld.executeOblivionStopCombat(ptrFor(*actor));
                }
                trace(name + " actor=" + actor->serialize());
                return std::int64_t(0);
            }
            catch (const std::exception& error)
            {
                throw ObScript::RuntimeError("OBSV117", error.what(), name);
            }
        }
        if (name == "isincombat")
        {
            return std::int64_t(mWorld.isOblivionInCombat(objectKey()).value_or(false));
        }
        if (name == "getshouldattack")
        {
            const auto target = keyFromValue(argument(0));
            return std::int64_t(target
                ? MWMechanics::oblivionFightScore(mWorld, objectPtr(), ptrFor(*target)).value_or(0) : 0);
        }
        if (name == "getcombattarget")
        {
            const auto actor = objectKey();
            const auto selected = mWorld.getOblivionCombatTarget(actor).value_or(ESM::FormKey{});
            trace(name + " actor=" + actor.serialize() + " target=" + selected.serialize());
            return ObScript::ReferenceValue{ selected, {} };
        }
        if (name == "ispcamurderer")
            return std::int64_t(playerIsMurderer());
        if (name == "isspelltarget")
        {
            const auto spell = keyFromValue(argument(0));
            if (spell == ESM::FormKey::content("Oblivion.esm", 0x8f024))
                return std::int64_t(mWorld.isOblivionDemoralized(ESM4::runtimeReferenceKey(objectKey())));
            if (spell == sExecutionShock && objectKey() == sMuurine)
            {
                const auto* state = mWorld.findOblivionSavedReference(sMuurine);
                return std::int64_t(state && state->mCustomState.contains("obscript.execution_shock_hit"));
            }
            const auto* combat = mWorld.getOblivionCombatService();
            const auto* values = combat ? combat->findActorValues(ESM4::runtimeReferenceKey(objectKey())) : nullptr;
            if (spell == sXeddefenEmbrace)
                return std::int64_t(values && std::ranges::find(values->mFortifyEffects,
                    sXeddefenEmbrace, &ESM4::RuntimeFortifyEffect::mSpell) != values->mFortifyEffects.end());
            if (spell && objectPtr() == mWorld.getPlayerPtr() && mWorld.mOblivionRuntimeState
                && mWorld.mOblivionRuntimeState->mPlayerScriptedAbilities.contains(*spell))
                return std::int64_t(1);
            if (spell && values && values->mOwner == ESM4::ActorValueOwner::NonPlayer)
            {
                const auto* state = mWorld.findOblivionSavedReference(ESM4::runtimeReferenceKey(objectKey()));
                if (state && (state->mCustomState.contains(std::string(OblivionHealthAbilityPrefix) + spell->serialize())
                    || state->mCustomState.contains(std::string(OblivionMagicWeaknessAbilityPrefix) + spell->serialize())))
                    return std::int64_t(1);
                const auto* record = mStore.search<ESM4::Spell>(*spell);
                if (record && (!state || !state->mCustomState.contains(oblivionRemovedSpellKey(*spell))))
                {
                    const auto baseSpells = oblivionActorBaseSpells(mStore, values->mBase);
                    if (const auto health = resolveOblivionHealthAbility(*record); health && health->mFortify == 0.f
                        && std::ranges::find(baseSpells, record->mId) != baseSpells.end())
                        return std::int64_t(1);
                }
            }
            if (values && spell && values->mPassiveAbilities
                && std::ranges::find(*values->mPassiveAbilities, *spell, &ESM4::RuntimePassiveAbility::mSpell)
                    != values->mPassiveAbilities->end())
                return std::int64_t(1);
            if (values && spell && values->mBuoyancy && values->mBuoyancy->mSpell == *spell)
                return std::int64_t(1);
            return std::int64_t(values && spell && std::any_of(values->mFireWeakness.begin(), values->mFireWeakness.end(),
                [&](const auto& effect) { return effect.mSpell == *spell; }));
        }
        if (name == "issneaking")
        {
            const Ptr actor = objectPtr();
            return std::int64_t(!actor.isEmpty()
                && MWBase::Environment::get().getMechanicsManager()->isSneaking(actor));
        }
        if (name == "isswimming")
        {
            const Ptr actor = objectPtr();
            return std::int64_t(!actor.isEmpty() && actor.isInCell() && mWorld.isSwimming(actor));
        }
        if (name == "israining")
            return std::int64_t(!mWorld.getCurrentWeather().mRainEffect.empty());
        if (name == "isininterior")
        {
            const Ptr ptr = objectPtr();
            return std::int64_t(!ptr.isEmpty() && ptr.isInCell() && !ptr.getCell()->isExterior());
        }
        if (name == "isridinghorse")
        {
            const Ptr actor = objectPtr();
            return std::int64_t(oblivionAi() != nullptr && !actor.isEmpty() && oblivionAi()->handles(actor)
                && oblivionAi()->isRidingHorse(actor));
        }
        if (name == "isplayerinjail")
            return std::int64_t(mWorld.isPlayerInJail());
        if (name == "getamountsoldstolen" || name == "modamountsoldstolen")
        {
            const auto previous = ESM4::playerAmountSoldStolen(mWorld.mOblivionRuntimeState.get());
            if (name == "getamountsoldstolen")
                return std::int64_t(previous);
            const auto delta = ObScript::asInteger(argument(0));
            if (delta < std::numeric_limits<std::int32_t>::min() || delta > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "ModAmountSoldStolen requires an int32 delta", name);
            if (!mWorld.mOblivionRuntimeState)
                mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
            mWorld.mOblivionRuntimeState->mPlayer.mActorValues[ESM4::PlayerAmountSoldStolenKey]
                = ESM4::addPlayerAmountSoldStolen(previous, static_cast<std::int32_t>(delta));
            return std::int64_t(0);
        }
        if (name == "getpcmiscstat" || name == "modpcmiscstat")
        {
            const auto index = ObScript::asInteger(argument(0));
            const auto previous = playerMiscStat(index);
            if (name == "getpcmiscstat") return std::int64_t(previous);
            const auto delta = ObScript::asInteger(argument(1));
            if (delta < std::numeric_limits<std::int32_t>::min() || delta > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "ModPCMiscStat requires an int32 delta", name);
            if (!mWorld.mOblivionRuntimeState)
                mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
            mWorld.mOblivionRuntimeState->mPlayer.mActorValues[ESM4::playerMiscStatKey(index)]
                = ESM4::addPlayerMiscStat(previous, static_cast<std::int32_t>(delta));
            return std::int64_t(0);
        }
        if (name == "getpcfame")
        {
            const auto player = mWorld.getPlayerPtr();
            return std::int64_t(player.isEmpty() ? 0 : player.getClass().getNpcStats(player).getReputation());
        }
        if (name == "getpcinfamy")
            return playerInfamy();
        if (arguments.empty() && (name == "getpcfactionmurder" || name == "getpcfactionsteal"))
        {
            // Keep argument-free queries from older tooling tied to their legacy save counters.
            if (!mWorld.mOblivionRuntimeState)
                return std::int64_t(0);
            const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
            const auto value = values.find(name == "getpcfactionmurder" ? "faction_murder" : "faction_steal");
            if (value == values.end())
                return std::int64_t(0);
            const double integer = std::trunc(value->second);
            if (!std::isfinite(integer) || integer < -0x1p63 || integer >= 0x1p63)
                throw ObScript::RuntimeError("OBSV117", "Legacy Player counter cannot fit int64 storage", name);
            return static_cast<std::int64_t>(integer);
        }
        if (name == "modpcinfamy" || name == "modpcfame")
        {
            const auto delta = ObScript::asInteger(argument(0));
            if (delta < std::numeric_limits<std::int32_t>::min() || delta > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "Player reputation mutation requires an int32 delta", name);
            const bool applied = name == "modpcinfamy"
                ? mWorld.modifyOblivionPlayerInfamy(static_cast<std::int32_t>(delta))
                : mWorld.modifyOblivionPlayerFame(static_cast<std::int32_t>(delta));
            if (!applied)
                throw ObScript::RuntimeError("OBSV117", "Native Player reputation is not ready", name);
            return std::int64_t(0);
        }
        if (name == "setpcinfamy" || name == "setpcfame")
        {
            const auto amount = ObScript::asInteger(argument(0));
            if (amount < std::numeric_limits<std::int32_t>::min() || amount > std::numeric_limits<std::int32_t>::max())
                throw ObScript::RuntimeError("OBSV117", "Player reputation assignment requires an int32 amount", name);
            // SetPCInfamy uses the same delta update as ModPCInfamy, including its bounty accumulator reset.
            const bool applied = name == "setpcinfamy"
                ? mWorld.modifyOblivionPlayerInfamy(std::bit_cast<std::int32_t>(
                    static_cast<std::uint32_t>(amount) - static_cast<std::uint32_t>(playerInfamy())))
                : mWorld.requestOblivionReputation(mWorld.getPlayerPtr(), static_cast<int>(amount));
            if (!applied)
                throw ObScript::RuntimeError("OBSV117", "Native Player reputation is not ready", name);
            trace(name + " amount=" + std::to_string(amount));
            return std::int64_t(0);
        }
        if (name == "modpcskill")
        {
            try
            {
                const auto skill = ESM4::actorValueIndex(lower(ObScript::valueString(argument(0))));
                const auto count = ObScript::asInteger(argument(1));
                if (!skill || *skill < 12 || *skill > 32 || count < 0
                    || count > std::numeric_limits<std::int32_t>::max())
                    throw std::invalid_argument("ModPCSkill requires a skill and nonnegative int32 level count");
                if (count == 0) return std::int64_t(0);
                mWorld.updateOblivionPlayerSkill(*skill, static_cast<std::int32_t>(count));
                return std::int64_t(0);
            }
            catch (const std::exception& error)
            {
                throw ObScript::RuntimeError("OBSV117", error.what(), name);
            }
        }
        if (name == "getlevel")
        {
            if (ESM4::runtimeReferenceKey(objectKey()) == ESM::FormKey::dynamic("player", 1))
            {
                const auto player = mWorld.getPlayerPtr();
                if (!player.isEmpty())
                    return std::int64_t(player.getClass().getCreatureStats(player).getLevel());
            }
            return std::int64_t(1);
        }
        if (name == "getvampire")
        {
            try
            {
                if (const auto native = mWorld.getOblivionVampire(objectKey()))
                    return std::int64_t(*native);
            }
            catch (const std::invalid_argument& error)
            {
                throw ObScript::RuntimeError("OBSV115", error.what(), name);
            }
            // Retain legacy storage only when no native actor authority exists.
            if (objectKey() == ESM::FormKey::dynamic("player", 1))
            {
                if (!mWorld.mOblivionRuntimeState)
                    return std::int64_t(0);
                const auto value = mWorld.mOblivionRuntimeState->mPlayer.mActorValues.find("vampire");
                return std::int64_t(value == mWorld.mOblivionRuntimeState->mPlayer.mActorValues.end()
                        ? 0 : value->second);
            }
            if (const ESM4::RuntimeReferenceState* state = referenceState(objectKey()))
            {
                const auto value = state->mCustomState.find("obscript.vampire");
                if (value != state->mCustomState.end())
                {
                    if (const auto* number = std::get_if<std::int64_t>(&value->second))
                        return *number;
                    if (const auto* enabled = std::get_if<bool>(&value->second))
                        return std::int64_t(*enabled);
                }
            }
            return std::int64_t(0);
        }
        if (name == "getcurrenttime")
            return double(mWorld.getTimeStamp().getHour());
        if (name == "getdayofweek")
        {
            // Original5051D0 ->402C40 truncates GameDaysPassed and takes the
            // unsigned low32 remainder. The world owns this integer counter.
            return std::int64_t(static_cast<std::uint32_t>(
                mWorld.mGlobalVariables[Globals::sDaysPassed].getInteger()) % 7);
        }
        if (name == "addachievement")
        {
            // The original PC command table dispatches to977C50: success,
            // without extracting arguments or changing game/platform state.
            trace("addachievement pc-noop");
            return std::int64_t(0);
        }
        if (name == "getinfaction" || name == "getpcinfaction")
        {
            const auto faction = keyFromValue(argument(0));
            const auto member = name == "getpcinfaction" ? ESM::FormKey::dynamic("player", 1) : objectKey();
            return std::int64_t(faction && mWorld.isInOblivionFaction(member, *faction));
        }
        if (name.starts_with("getpc") || name.starts_with("setpc"))
        {
            static constexpr std::pair<std::string_view, ESM4::FactionFlag> commands[]{
                {"pcexpelled", ESM4::FactionFlag::PlayerExpelled},
                {"pcfactionsteal", ESM4::FactionFlag::PlayerTheft},
                {"pcfactionmurder", ESM4::FactionFlag::PlayerMurder},
                {"pcfactionattack", ESM4::FactionFlag::PlayerAttack},
            };
            for (const auto& [suffix, flag] : commands)
            {
                if (std::string_view(name).substr(3) != suffix) continue;
                const auto faction = keyFromValue(argument(0));
                if (name.starts_with("get"))
                {
                    const auto flags = faction ? mWorld.getOblivionPlayerFactionFlags(*faction) : std::nullopt;
                    return std::int64_t((flags.value_or(0) & static_cast<std::uint8_t>(flag)) != 0);
                }
                if (!faction || !mWorld.setOblivionPlayerFactionFlag(
                        *faction, flag, ObScript::asInteger(argument(1)) != 0))
                    throw ObScript::RuntimeError("OBSV117", "Player faction flag requires a resolved faction", name);
                return std::int64_t(0);
            }
        }
        if (name == "getgold")
        {
            const auto actor = objectPtr();
            return std::int64_t(actor.isEmpty() || !actor.getClass().isActor() ? 0
                : actor.getClass().getContainerStore(actor).count(ContainerStore::sGoldId));
        }
        if (name == "getfactionrankdifference")
        {
            const auto faction = keyFromValue(argument(0));
            const auto other = keyFromValue(argument(1));
            if (!faction || !other) return std::int64_t(0);
            const auto first = mWorld.getOblivionFactionRank(objectKey(), *faction);
            const auto second = mWorld.getOblivionFactionRank(ESM4::runtimeReferenceKey(*other), *faction);
            return std::int64_t(first == -1 || second == -1 ? 0 : int(first) - int(second));
        }
        if (name == "getfactionrank" || name == "setfactionrank")
        {
            const bool setting = name == "setfactionrank";
            if (arguments.size() != (setting ? 2 : 1))
                throw ObScript::RuntimeError("OBSV117", "Faction rank requires a faction and, for SetFactionRank, a rank", name);
            const auto faction = keyFromValue(argument(0));
            if (!setting)
                return std::int64_t(faction ? mWorld.getOblivionFactionRank(objectKey(), *faction) : -1);
            if (!faction || !mWorld.setOblivionFactionRank(objectKey(), *faction, boundedCount(argument(1))))
                throw ObScript::RuntimeError("OBSV117", "SetFactionRank requires a resolved actor and faction", name);
            trace("setfactionrank ref=" + objectKey().serialize() + " faction=" + faction->serialize()
                + " rank=" + std::to_string(mWorld.getOblivionFactionRank(objectKey(), *faction)));
            return std::int64_t(0);
        }
        if (name == "closeobliviongate")
        {
            const auto key = objectKey();
            const auto* reference = mStore.search<ESM4::Reference>(key);
            const auto* door = reference ? mStore.search<ESM4::Door>(reference->mBaseKey) : nullptr;
            if (!door || !(door->mDoorFlags & ESM4::Door::Flag_OblivionGate))
                return std::int64_t(0);
            // The battlefield gates have no linked plane to reset. The saved destroyed
            // flag stops their spawners and drives the ordinary gate collapse on load.
            if (!reference->mDoor.destDoor.isZeroOrUnset())
                throw ObScript::RuntimeError("OBSV115", "Closing a linked gate by reference requires its plane state", name);
            if (auto* state = referenceState(key))
            {
                state->mCustomState["obscript.destroyed"] = true;
                trace("closed-oblivion-gate ref=" + key.serialize());
            }
            return std::int64_t(0);
        }
        if (name == "closecurrentobliviongate")
        {
            const Ptr player = mWorld.getPlayerPtr();
            if (!player.isInCell()) return std::int64_t(0);
            const auto* cell = mStore.get<ESM4::Cell>().search(player.getCell()->getCell()->getId());
            const auto* exit = cell ? findOblivionGateExit(mStore, *cell, mWorld.mOblivionRuntimeState.get()) : nullptr;
            if (!exit) return std::int64_t(0);
            ESM::FormKey gate;
            if (exit->mDoor.destDoor.isZeroOrUnset())
            {
                const auto* outside = pairedOblivionGate(mStore, mWorld.mOblivionRuntimeState.get(), *exit);
                const auto* marker = outside ? mStore.get<ESM4::Reference>().search(outside->mTeleportMarker) : nullptr;
                if (!marker) return std::int64_t(0);
                gate = outside->mFormKey;
                teleportOblivionParty(mWorld, oblivionGateLandingCell(mWorld, *marker), marker->mPos);
            }
            else
            {
                const Ptr door = ptrFor(exit->mFormKey);
                if (door.isEmpty() || !door.getCellRef().getTeleport()) return std::int64_t(0);
                gate = mResolver.toFormKey(exit->mDoor.destDoor);
                teleportOblivionParty(mWorld, door.getCellRef().getDestCell(), door.getCellRef().getDoorDest());
            }
            if (auto* state = referenceState(gate))
                state->mCustomState["obscript.destroyed"] = true;
            trace("closed-oblivion-gate ref=" + gate.serialize() + " exit=" + exit->mFormKey.serialize());
            return std::int64_t(0);
        }
        if (name == "getdestroyed")
        {
            const ESM4::RuntimeReferenceState* state = referenceState(objectKey());
            if (state != nullptr)
            {
                const auto destroyed = state->mCustomState.find("obscript.destroyed");
                if (destroyed != state->mCustomState.end())
                    if (const bool* value = std::get_if<bool>(&destroyed->second))
                        return std::int64_t(*value);
            }
            return std::int64_t(0);
        }
        if (name == "setnoavoidance" || name == "setallreachable" || name == "setallvisible")
        {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat || arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV115", "Pathing command requires native frame authority and an integer", name);
            const bool enabled = boundedCount(argument(0)) != 0;
            if (name == "setnoavoidance") combat->setNoAvoidance(enabled);
            else if (name == "setallreachable") combat->setAllReachable(enabled);
            else combat->setAllVisible(enabled);
            return std::int64_t(0);
        }
        if (name == "setsceneiscomplex")
        {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat || arguments.empty())
                throw ObScript::RuntimeError("OBSV115", "SetSceneIsComplex requires native frame authority and an integer", name);
            combat->setSceneIsComplex(boundedCount(argument(0)) != 0);
            trace("setsceneiscomplex value=" + std::string(combat->sceneIsComplex() ? "true" : "false"));
            if (auto* observation = mWorld.getOblivionObservation())
                observation->record("scene-complex-command", {{"value", combat->sceneIsComplex()}});
            return std::int64_t(0);
        }
        if (name == "setcrimegold" || name == "modcrimegold")
        {
            if (arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV115", "Crime gold command requires one integer amount", name);
            const auto requested = boundedCount(argument(0));
            const Ptr actor = objectPtr();
            if (actor.isEmpty() || !actor.getClass().isActor())
                return std::int64_t(0);
            ensureScriptActorValues(objectKey());
            auto* combat = mWorld.getOblivionCombatService();
            const auto* current = combat ? combat->findActorValues(ESM4::runtimeReferenceKey(objectKey())) : nullptr;
            if (!current || !current->mBounty)
                throw ObScript::RuntimeError("OBSV115", "Crime gold command requires owned native bounty storage", name);
            auto values = *current;
            const bool player = values.mOwner == ESM4::ActorValueOwner::Player;
            float delta = static_cast<float>(requested);
            if (name == "setcrimegold")
            {
                // SetCrimeGold subtracts the legal query, including its positive sub-one minimum.
                const float old = ESM4::queryCrimeBounty(*values.mBounty, player, values.mPlayerInShiveringIsles);
                delta = static_cast<float>(double(requested) - old);
            }
            values.mBounty = ESM4::modifyCrimeBounty(
                *values.mBounty, delta, player, values.mPlayerInShiveringIsles).mState;
            if (player)
                combat->publishPlayerValues(mWorld.getPlayer(), std::move(values),
                    resolveOblivionPlayerDynamicBaseSettings(mStore));
            else
                combat->publishNonPlayerValues(actor, std::move(values));
            trace(name + " ref=" + objectKey().serialize() + " requested=" + std::to_string(requested));
            return std::int64_t(0);
        }
        if (name == "getcrimegold" || name == "canpaycrimegold")
        {
            const Ptr actor = objectPtr();
            if (actor.isEmpty() || !actor.getClass().isActor())
                return std::int64_t(0);
            ensureScriptActorValues(objectKey());
            const auto* combat = mWorld.getOblivionCombatService();
            const auto bounty = combat ? combat->crimeBounty(objectKey()) : std::nullopt;
            if (!bounty)
                throw ObScript::RuntimeError("OBSV115", "native bounty query requires actor authority", name);
            if (name == "getcrimegold")
                return double(*bounty);
            return std::int64_t(actor.getClass().getContainerStore(actor).count(ContainerStore::sGoldId) >= *bounty);
        }
        if (name == "getisclassdefault")
            return std::int64_t(oblivionIsClassDefault(mWorld, keyFromValue(argument(0)).value_or(ESM::FormKey{})));
        if (name == "getclassdefaultmatch")
            return std::int64_t(oblivionClassDefaultMatch(mWorld));
        if (name == "isturnarrest")
        {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat)
                throw ObScript::RuntimeError("OBSV115", "IsTurnArrest requires native runtime authority", name);
            return std::int64_t(combat->consumeTurnArrest());
        }
        if (name == "setplayerinseworld")
        {
            auto* combat = mWorld.getOblivionCombatService();
            if (!combat || !combat->playerInShiveringIsles().has_value() || arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV115", "SetPlayerInSEWorld requires native Player authority and an integer", name);
            // Original 0050EA30 writes the argument's truth value to the Player realm byte.
            const bool inShiveringIsles = boundedCount(argument(0)) != 0;
            combat->setPlayerInShiveringIsles(mWorld.getPlayer(), inShiveringIsles,
                resolveOblivionPlayerDynamicBaseSettings(mStore));
            trace("setplayerinseworld value=" + std::to_string(inShiveringIsles));
            return std::int64_t(0);
        }
        if (name == "getplayerinseworld")
        {
            const auto* combat = mWorld.getOblivionCombatService();
            const auto realm = combat ? combat->playerInShiveringIsles() : std::nullopt;
            if (!realm)
                throw ObScript::RuntimeError("OBSV115", "native Player realm query requires actor authority", name);
            return std::int64_t(*realm);
        }

        if (name == "getav" || name == "getactorvalue" || name == "getbaseav" || name == "getbaseactorvalue")
        {
            const std::string attribute = lower(ObScript::valueString(argument(0)));
            const bool base = name == "getbaseav" || name == "getbaseactorvalue";
            try
            {
                const auto index = ESM4::actorValueIndex(attribute);
                if (const auto native = mWorld.getOblivionScriptActorValue(objectKey(), index.value_or(255), base))
                    return *native;
            }
            catch (const std::invalid_argument& error)
            {
                throw ObScript::RuntimeError("OBSV115", error.what(), name);
            }
            if (objectKey() == ESM::FormKey::dynamic("player", 1))
            {
                const Ptr player = mWorld.getPlayerPtr();
                const MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
                const MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
                static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility",
                    "speed", "endurance", "personality", "luck" };
                for (std::size_t i = 0; i < attributeNames.size(); ++i)
                    if (attribute == attributeNames[i])
                    {
                        const MWMechanics::AttributeValue& value
                            = stats.getAttribute(ESM::Attribute::indexToRefId(i));
                        return base ? double(value.getBase()) : double(value.getModified());
                    }
                static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt",
                    "handtohand", "heavyarmor", "alchemy", "alteration", "conjuration", "destruction",
                    "illusion", "mysticism", "restoration", "acrobatics", "lightarmor", "marksman",
                    "mercantile", "security", "sneak", "speechcraft" };
                static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics,
                    ESM::Skill::LongBlade, ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand,
                    ESM::Skill::HeavyArmor, ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration,
                    ESM::Skill::Destruction, ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration,
                    ESM::Skill::Acrobatics, ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile,
                    ESM::Skill::Security, ESM::Skill::Sneak, ESM::Skill::Speechcraft };
                for (std::size_t i = 0; i < skillNames.size(); ++i)
                    if (attribute == skillNames[i])
                    {
                        const MWMechanics::SkillValue& value = npcStats.getSkill(ESM::RefId(skillIds[i]));
                        return base ? double(value.getBase()) : double(value.getModified());
                    }
                const auto dynamic = [&](const MWMechanics::DynamicStat<float>& value) {
                    return base ? double(value.getBase()) : double(value.getCurrent());
                };
                if (attribute == "health") return dynamic(stats.getHealth());
                if (attribute == "magicka") return dynamic(stats.getMagicka());
                if (attribute == "fatigue") return dynamic(stats.getFatigue());
                if (attribute == "encumbrance") return double(player.getClass().getEncumbrance(player));
                if (attribute == "carryweight") return double(player.getClass().getCapacity(player));
                if (attribute == "level") return double(stats.getLevel());
                return double(0);
            }
            if (const ESM4::RuntimeReferenceState* state = referenceState(objectKey()))
            {
                const auto value = state->mCustomState.find("obscript.av." + attribute);
                if (value != state->mCustomState.end())
                    if (const double* number = std::get_if<double>(&value->second))
                        return *number;
            }
            return double(0);
        }
        if (name == "setav" || name == "setactorvalue" || name == "forceav" || name == "forceactorvalue"
            || name == "modav" || name == "modactorvalue")
        {
            const std::string attribute = lower(ObScript::valueString(argument(0)));
            const double value = ObScript::asNumber(argument(1));
            const bool mod = name == "modav" || name == "modactorvalue";
            const auto key = ESM4::runtimeReferenceKey(objectKey());
            if (const auto* combat = mWorld.getOblivionCombatService(); combat && combat->findActorValues(key))
            {
                try
                {
                    const auto index = ESM4::actorValueIndex(attribute);
                    const auto requested = ObScript::asInteger(argument(1));
                    if (!index || !std::isfinite(value) || requested < std::numeric_limits<std::int32_t>::min()
                        || requested > std::numeric_limits<std::int32_t>::max())
                        throw std::invalid_argument("native actor-value command requires a known value and int32 argument");
                    const auto nativeCommand = mod ? ESM4::ActorValueCommand::Mod
                        : name == "setav" || name == "setactorvalue" ? ESM4::ActorValueCommand::Set
                        : ESM4::ActorValueCommand::Force;
                    if (!mWorld.executeOblivionActorValueCommand(key, *index, nativeCommand,
                            ESM4::ActorValueCommandSource::Script, static_cast<std::int32_t>(requested)))
                        throw std::invalid_argument("native actor-value command requires a registered actor");
                    return std::int64_t(0);
                }
                catch (const std::exception& error)
                {
                    throw ObScript::RuntimeError("OBSV115", error.what(), name);
                }
            }
            if (objectKey() == ESM::FormKey::dynamic("player", 1))
            {
                const Ptr player = mWorld.getPlayerPtr();
                MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
                MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
                static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility",
                    "speed", "endurance", "personality", "luck" };
                bool applied = false;
                for (std::size_t i = 0; i < attributeNames.size(); ++i)
                    if (attribute == attributeNames[i])
                    {
                        MWMechanics::AttributeValue actorValue = stats.getAttribute(ESM::Attribute::indexToRefId(i));
                        actorValue.setBase(static_cast<float>(mod ? actorValue.getBase() + value : value),
                            !mod);
                        stats.setAttribute(ESM::Attribute::indexToRefId(i), actorValue);
                        applied = true;
                    }
                static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt",
                    "handtohand", "heavyarmor", "alchemy", "alteration", "conjuration", "destruction",
                    "illusion", "mysticism", "restoration", "acrobatics", "lightarmor", "marksman",
                    "mercantile", "security", "sneak", "speechcraft" };
                static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics,
                    ESM::Skill::LongBlade, ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand,
                    ESM::Skill::HeavyArmor, ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration,
                    ESM::Skill::Destruction, ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration,
                    ESM::Skill::Acrobatics, ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile,
                    ESM::Skill::Security, ESM::Skill::Sneak, ESM::Skill::Speechcraft };
                for (std::size_t i = 0; i < skillNames.size(); ++i)
                    if (attribute == skillNames[i])
                    {
                        MWMechanics::SkillValue& actorValue = npcStats.getSkill(ESM::RefId(skillIds[i]));
                        actorValue.setBase(static_cast<float>(mod ? actorValue.getBase() + value : value),
                            !mod);
                        applied = true;
                    }
                const auto setDynamic = [&](MWMechanics::DynamicStat<float> actorValue, auto setter) {
                    if (mod)
                        actorValue.setCurrent(actorValue.getCurrent() + static_cast<float>(value), true, true);
                    else
                    {
                        actorValue.setBase(static_cast<float>(value));
                        actorValue.setCurrent(static_cast<float>(value), true, true);
                    }
                    (stats.*setter)(actorValue);
                    applied = true;
                };
                if (attribute == "health") setDynamic(stats.getHealth(), &MWMechanics::CreatureStats::setHealth);
                else if (attribute == "magicka")
                    setDynamic(stats.getMagicka(), &MWMechanics::CreatureStats::setMagicka);
                else if (attribute == "fatigue")
                    setDynamic(stats.getFatigue(), &MWMechanics::CreatureStats::setFatigue);
                else if (attribute == "level")
                {
                    stats.setLevel(static_cast<int>(mod ? stats.getLevel() + value : value));
                    applied = true;
                }
                if (applied)
                    mWorld.mOblivionRuntimeState
                        = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
            }
            else if (ESM4::RuntimeReferenceState* state = referenceState(objectKey()))
            {
                ESM4::RuntimeValue& saved = state->mCustomState["obscript.av." + attribute];
                double current = 0;
                if (const double* number = std::get_if<double>(&saved))
                    current = *number;
                saved = mod ? current + value : value;
            }
            return std::int64_t(0);
        }
        if (name == "setdestroyed")
        {
            if (ESM4::RuntimeReferenceState* state = referenceState(objectKey()))
                state->mCustomState["obscript.destroyed"]
                    = ObScript::asInteger(argument(0)) != 0;
            return std::int64_t(0);
        }
        if (name == "disablelinkedpathpoints" || name == "enablelinkedpathpoints")
        {
            const bool enabled = name == "enablelinkedpathpoints";
            const ESM::FormKey object = objectKey();
            if (oblivionAi() == nullptr || object.isNull())
                throw ObScript::RuntimeError("OBSV109", "Linked path-point command requires a native object context", name);
            // The original shared Citadel Hall door script also runs on
            // references without PGRL links. Nothing changes in that case,
            // but its initializer and activation statements must continue.
            const bool changed = oblivionAi()->setLinkedPathPoints(object, enabled);
            trace(name + " object=" + object.serialize() + " changed=" + (changed ? "true" : "false"));
            return std::int64_t(changed);
        }

        if (name == "getiscurrentweather")
        {
            const auto weather = keyFromValue(argument(0));
            const auto id = weather ? mResolver.toFormId(*weather) : std::nullopt;
            auto* manager = mWorld.mWeatherManager.get();
            const auto* next = manager->getNextWeather();
            // Native scripts see the incoming identity once its fade starts,
            // even while the outgoing weather still dominates the sky.
            const auto* current = next && manager->getTransitionFactor() < 1.f
                ? next : manager->getWeather(manager->getWeatherID());
            return std::int64_t(id && current && current->mId == ESM::RefId(*id));
        }
        if (name == "setweather" || name == "sw")
        {
            const auto weather = keyFromValue(argument(0));
            const auto id = weather ? mResolver.toFormId(*weather) : std::nullopt;
            const bool persistent = arguments.size() >= 2 && ObScript::asInteger(argument(1)) != 0;
            const bool changed = id && mWorld.mWeatherManager->transitionWeatherOverride(ESM::RefId(*id), persistent);
            trace("setweather weather=" + (weather ? weather->serialize() : std::string("null"))
                + " override=" + (persistent ? "true" : "false")
                + " applied=" + (changed ? "true" : "false"));
            return std::int64_t(changed);
        }
        if (name == "forceweather" || name == "fw")
        {
            const auto weather = keyFromValue(argument(0));
            const auto id = weather ? mResolver.toFormId(*weather) : std::nullopt;
            const bool persistent = arguments.size() >= 2 && ObScript::asInteger(argument(1)) != 0;
            const bool changed = id && mWorld.mWeatherManager->forceWeatherOverride(ESM::RefId(*id), persistent);
            trace("forceweather weather=" + (weather ? weather->serialize() : std::string("null"))
                + " override=" + (persistent ? "true" : "false")
                + " applied=" + (changed ? "true" : "false"));
            return std::int64_t(changed);
        }
        if (name == "releaseweatheroverride")
        {
            mWorld.mWeatherManager->releaseWeatherOverride();
            trace("releaseweatheroverride");
            return std::int64_t(0);
        }

        if (name == "playsound" || name == "playsound3d")
        {
            const auto sound = keyFromValue(argument(0));
            const auto id = sound ? mResolver.toFormId(*sound) : std::nullopt;
            bool loop = false;
            if (id)
            {
                if (const ESM4::Sound* record = mStore.get<ESM4::Sound>().search(ESM::RefId(*id)))
                    loop = (record->mData.flags & ESM4::Sound::Flag_Loop) != 0;
                else if (const ESM4::SoundReference* soundReference
                    = mStore.get<ESM4::SoundReference>().search(ESM::RefId(*id)))
                    loop = (soundReference->mLoopInfo.flags & 0x1) != 0;
            }
            const MWSound::PlayMode mode = loop
                ? (name == "playsound3d" ? MWSound::PlayMode::LoopRemoveAtDistance
                                          : MWSound::PlayMode::LoopNoEnv)
                : MWSound::PlayMode::Normal;
            MWBase::Sound* played = nullptr;
            if (id)
            {
                MWBase::SoundManager* manager = MWBase::Environment::get().getSoundManager();
                const Ptr ptr = objectPtr();
                if (name == "playsound3d" && !ptr.isEmpty())
                    played = manager->playSound3D(ptr, ESM::RefId(*id), 1.f, 1.f, MWSound::Type::Sfx,
                        mode);
                else
                    played = manager->playSound(
                        ESM::RefId(*id), 1.f, 1.f, MWSound::Type::Sfx, mode);
            }
            trace(name + " sound=" + (sound ? sound->serialize() : std::string("null"))
                + " ref=" + objectKey().serialize() + " played=" + (played ? "true" : "false"));
            return std::int64_t(played != nullptr);
        }

        if (name == "startconversation")
        {
            // NPC conversations follow the authored INFO links. Audio pacing
            // is separate from the mechanical response/result progression.
            Ptr speaker = objectPtr();
            const auto targetKey = keyFromValue(argument(0));
            Ptr listener = targetKey ? ptrFor(*targetKey) : Ptr{};
            const auto available = [](const Ptr& actor) {
                return !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4
                    && actor.getRefData().isEnabled() && actor.getCellRef().getCount() > 0
                    && !actor.getClass().getCreatureStats(actor).isDead();
            };
            // A script can name its own actor as the listener for an authored speech.
            if (!available(speaker) || (speaker == listener && arguments.size() <= 1))
                return std::int64_t(0);
            if (listener == mWorld.getPlayerPtr())
            {
                // The Player's projected record is not a TES4 NPC. Default
                // Player conversations use the normal GREETING window path,
                // which owns choices, result scripts and the talked-to flag.
                if (listener.isEmpty()
                    || listener.getClass().getCreatureStats(listener).isDead())
                    return std::int64_t(0);
                auto windows = MWBase::Environment::get().getWindowManager();
                // A repeating GameMode trigger must leave the current INFO and its
                // choices intact. Dialogue result scripts can explicitly chain topics.
                if ((arguments.size() <= 1 || context.mEvent == "gamemode")
                    && windows->containsMode(MWGui::GM_Dialogue))
                    return std::int64_t(0);
                if (arguments.size() > 1)
                {
                    const auto topic = keyFromValue(argument(1));
                    if (!topic || !MWBase::Environment::get().getDialogueManager()
                            ->startScriptedDialogue(speaker, *topic))
                        return std::int64_t(0);
                    trace("conversation-player ref=" + keyFor(speaker).serialize()
                        + " topic=" + topic->serialize());
                    return std::int64_t(1);
                }
                if (mDepth == 0)
                    return std::int64_t(openPlayerGreeting(speaker));
                // The script can still assign the quest local read by the
                // greeting after it requests the conversation.
                if (!mPendingPlayerGreeting.isNull()) return std::int64_t(0);
                mPendingPlayerGreeting = keyFor(speaker);
                return std::int64_t(1);
            }
            if (!available(listener))
                return std::int64_t(0);
            const auto root = arguments.size() > 1 ? keyFromValue(argument(1)) : mStore.findEsm4FormKey("HELLO");
            if (!root) return std::int64_t(0);
            const auto owner = keyFor(speaker);
            if (mConversations.contains(owner)) return std::int64_t(0);
            // An interrupted rendezvous must wait for the quest's daily reset.
            // Nelrene can still be near her marker after she spots the player.
            static const auto eavesdrop = ESM::FormKey::content("oblivion.esm", 0x081178);
            static const auto nelrene = ESM::FormKey::content("oblivion.esm", 0x013bd4);
            static const auto mazaddha = ESM::FormKey::content("oblivion.esm", 0x01586b);
            if (*root == eavesdrop && owner == nelrene && *targetKey == mazaddha
                && numericScriptValue(loadScriptLocal(mazaddha, "ConvoCheck")) != 0)
                return std::int64_t(0);
            return advanceConversation(owner, {keyFor(listener), {}}, selectNativeDialogueInfo(*root, speaker, listener));
        }

        if (name == "showdialogsubtitles")
        {
            mShowDialogSubtitles = ObScript::asBoolean(argument(0));
            trace("showdialogsubtitles enabled=" + std::to_string(mShowDialogSubtitles));
            return std::int64_t(0);
        }

        if (name == "say" || name == "sayto")
        {
            const Ptr speaker = objectPtr();
            const std::size_t topicArg = name == "sayto" ? 1 : 0;
            const std::size_t voiceArg = name == "sayto" ? 3 : 2;
            const auto topic = keyFromValue(argument(topicArg));
            const auto voiceType = keyFromValue(argument(voiceArg));
            const auto targetKey = name == "sayto" ? keyFromValue(argument(0)) : std::nullopt;
            // Original5118D0 skips speech before INFO/condition/RNG queries
            // without a speech process. An unmaterialized native actor cannot
            // supply that process; do not turn its zero result into dialogue.
            const ESM::FormKey speakerKey = objectKey();
            if (speaker.isEmpty()
                && (mStore.get<ESM4::ActorCharacter>().search(speakerKey)
                    || mStore.get<ESM4::ActorCreature>().search(speakerKey)))
            {
                trace(name + " topic=" + (topic ? topic->serialize() : std::string("null"))
                    + " ref=" + speakerKey.serialize() + " duration=0 resident=false");
                return double(0);
            }
            const Ptr listener = targetKey ? ptrFor(*targetKey) : mWorld.getPlayerPtr();
            // A talking object supplies the position for playback. The NPC in Say's voice
            // argument supplies the speaker identity for INFO conditions such as GetIsID.
            std::optional<LiveCellRef<ESM4::Npc>> voiceActor;
            Ptr dialogueSubject = speaker;
            if (!speaker.isEmpty() && !speaker.getClass().isActor() && voiceType)
            {
                if (const auto* npc = mStore.search<ESM4::Npc>(*voiceType))
                {
                    ESM4::ActorCharacter placement{};
                    placement.mBaseObj = npc->mId;
                    placement.mBaseKey = npc->mFormKey;
                    placement.mPos = speaker.getRefData().getPosition();
                    voiceActor.emplace(placement, npc);
                    dialogueSubject = Ptr(&*voiceActor, speaker.getCell());
                }
            }
            const auto selectedInfo = topic ? selectNativeDialogueInfo(*topic, dialogueSubject, listener) : std::nullopt;
            if (!selectedInfo)
            {
                trace(name + " topic=" + (topic ? topic->serialize() : std::string("null"))
                    + " voice=missing");
                return double(0);
            }
            // ScriptSay/SayTo's loaded process calls response6B7C30 before
            // testing audio availability. Missing files retain selection and
            // its result/history effects (original62AD74..62ADF4).
            const auto* info = mStore.search<ESM4::DialogInfo>(*selectedInfo);
            if (info && !(info->mInfoFlags & ESM4::INFO_RunImmediately))
            {
                // The response callback teaches INFO NAME topics to the Player
                // before executing the result, regardless of the speech target.
                for (const auto& topicKey : info->mAddedTopics)
                {
                    const auto* addedTopic = mStore.search<ESM4::Dialogue>(topicKey);
                    if (!addedTopic || (addedTopic->mFlags & ESM4::Rec_Deleted))
                        continue;
                    MWBase::Environment::get().getDialogueManager()->addTopic(ESM::RefId(addedTopic->mId));
                    trace("speech addtopic info=" + selectedInfo->serialize() + " topic=" + topicKey.serialize());
                }
            }
            dispatchDialogueResponseResult(*selectedInfo, speaker);
            const auto voice = findNativeVoice(*selectedInfo, speaker, voiceType.value_or(ESM::FormKey{}));
            if (voice.mFiles.empty())
            {
                trace(name + " topic=" + topic->serialize() + " info=" + voice.mInfo.serialize()
                    + " responses=0 voice=missing duration=0");
                return double(0);
            }
            const double duration = playNativeVoiceFiles(speaker, *selectedInfo, voice.mFiles, targetKey ? listener : Ptr{});
            trace(name + " topic=" + topic->serialize() + " info=" + voice.mInfo.serialize()
                + " responses=" + std::to_string(voice.mFiles.size()) + " voice=" + voice.mFiles.front()
                + " duration=" + std::to_string(duration));
            return duration;
        }

        if (name == "playbink")
        {
            const std::string video = ObScript::valueString(argument(0));
            const bool allowSkipping = arguments.size() < 2 || ObScript::asInteger(argument(1)) != 0;
            MWBase::Environment::get().getWindowManager()->playVideo(video, allowSkipping);
            trace("playbink video=" + video + " skipping=" + (allowSkipping ? "true" : "false"));
            return std::int64_t(0);
        }

        if (name == "showracemenu" || name == "showclassmenu" || name == "showbirthsignmenu")
        {
            MWBase::WindowManager* window = MWBase::Environment::get().getWindowManager();
            // Native scripts can open these independently. Do not stack stale character-generation dialogs, and
            // expose the real playable CLAS list directly instead of the Morrowind questionnaire choice screen.
            for (const MWGui::GuiMode characterMode : { MWGui::GM_Name, MWGui::GM_Race, MWGui::GM_Class,
                     MWGui::GM_ClassGenerate, MWGui::GM_ClassPick, MWGui::GM_ClassCreate, MWGui::GM_Birth,
                     MWGui::GM_Review })
                window->removeGuiMode(characterMode);
            const MWGui::GuiMode mode = name == "showracemenu" ? MWGui::GM_Race
                : name == "showclassmenu" ? MWGui::GM_ClassPick : MWGui::GM_Birth;
            window->pushGuiMode(mode);
            trace("character_menu command=" + name);
            return std::int64_t(0);
        }

        if (name == "enablefasttravel")
        {
            if (arguments.size() != 1)
                throw ObScript::RuntimeError("OBSV115", "EnableFastTravel requires one integer", name);
            const bool enabled = ObScript::asInteger(argument(0)) != 0;
            mWorld.enableTeleporting(enabled);
            trace("enablefasttravel enabled=" + std::to_string(enabled));
            return std::int64_t(0);
        }

        if (name == "enableplayercontrols" || name == "disableplayercontrols" || name == "getplayercontrolsdisabled")
        {
            MWBase::InputManager* input = MWBase::Environment::get().getInputManager();
            const auto selected = [&](std::size_t index) {
                return arguments.empty() || index >= arguments.size() || ObScript::asInteger(argument(index)) != 0;
            };
            if (name == "getplayercontrolsdisabled")
            {
                return std::int64_t(
                    (selected(0) && (!input->getControlSwitch("playercontrols")
                        || !input->getControlSwitch("playerjumping")))
                    || (selected(1) && (!input->getControlSwitch("playerfighting")
                        || !input->getControlSwitch("playermagic")))
                    || (selected(2) && !input->getControlSwitch("playerviewswitch"))
                    || (selected(3) && !input->getControlSwitch("playerlooking")));
            }
            const bool enable = name == "enableplayercontrols";
            if (selected(0))
            {
                input->toggleControlSwitch("playercontrols", enable);
                input->toggleControlSwitch("playerjumping", enable);
            }
            if (selected(1))
            {
                input->toggleControlSwitch("playerfighting", enable);
                input->toggleControlSwitch("playermagic", enable);
            }
            if (selected(2)) input->toggleControlSwitch("playerviewswitch", enable);
            if (selected(3)) input->toggleControlSwitch("playerlooking", enable);
            trace(name + " movement=" + (selected(0) ? "true" : "false")
                + " fighting=" + (selected(1) ? "true" : "false")
                + " view=" + (selected(2) ? "true" : "false")
                + " looking=" + (selected(3) ? "true" : "false"));
            return std::int64_t(0);
        }

        if (name == "cast")
        {
            const auto spell = keyFromValue(argument(0));
            const auto victim = keyFromValue(argument(1));
            if (spell && victim && mWorld.castOblivionScriptedUtilitySpell(objectPtr(), *spell, ptrFor(*victim)))
            {
                trace("cast source=" + objectKey().serialize() + " spell=" + spell->serialize()
                    + " target=" + victim->serialize() + " scripted-utility=true");
                return std::int64_t(0);
            }
            if (spell && victim && ESM4::runtimeReferenceKey(*victim) == ESM::FormKey::dynamic("player", 1)
                && objectPtr() == mWorld.getPlayerPtr() && mWorld.updateOblivionPlayerBoundSpells(*spell, 0))
            {
                trace("cast source=player spell=" + spell->serialize() + " target=player bound-equipment=true");
                return std::int64_t(0);
            }
            if (spell && victim && mWorld.castOblivionEnvironmentalFire(objectPtr(), *spell, *victim))
            {
                trace("cast source=" + objectKey().serialize() + " spell=" + spell->serialize()
                    + " target=" + victim->serialize() + " environmental-spell=true");
                return std::int64_t(0);
            }
        }

        if (name == "showmap")
        {
            const auto key = keyFromValue(argument(0));
            const auto* marker = key ? mStore.search<ESM4::Reference>(*key) : nullptr;
            if (marker && marker->mIsMapMarker)
            {
                const std::int64_t reveal = arguments.size() > 1 && ObScript::asBoolean(argument(1)) ? 3 : 1;
                auto* saved = referenceState(*key);
                if (!saved)
                    throw ObScript::RuntimeError("OBSV110", "Map marker has no placed reference state", name);
                auto it = saved->mCustomState.find(mapMarkerRevealKey);
                const auto previous = it == saved->mCustomState.end() ? 0 : std::get<std::int64_t>(it->second);
                const auto flags = marker->mMapMarkerFlags | previous;
                if ((flags & reveal) != reveal)
                {
                    saved->mCustomState[mapMarkerRevealKey] = previous | reveal;
                    if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    {
                        const auto id = mStore.findEsm4FormKey("sMapMarkerAdded");
                        const auto* setting = id ? mStore.search<ESM4::GameSetting>(*id) : nullptr;
                        const auto* message = setting ? std::get_if<std::string>(&setting->mData) : nullptr;
                        windows->messageBox(message ? *message : "Map marker added.");
                    }
                }
                trace("showmap ref=" + key->serialize() + " flags="
                    + std::to_string(flags | reveal));
            }
            return std::int64_t(1);
        }

        // These commands acknowledge state owned by later AI/UI/audio/magic
        // milestones without pretending their subsystem effect occurred. They
        // retain deterministic control-flow compatibility for M7 scripts.
        static const std::set<std::string, std::less<>> deferred{
            "cast", "addspell", "removespell",
            "modfactionrank" };
        if (deferred.contains(name))
        {
            trace("deferred command=" + name + " unit=" + context.mUnit.serialize());
            if (auto* observation = mWorld.getOblivionObservation())
                observation->diagnostic("deferred command=" + name + " unit=" + context.mUnit.serialize(), true);
            return std::int64_t(0);
        }

        throw ObScript::RuntimeError("OBSV100", "Unsupported ObScript command " + name, name);
    }

    std::int64_t OblivionScriptManager::playerInfamy() const
    {
        if (const auto infamy = mWorld.getOblivionPlayerInfamy()) return *infamy;
        if (!mWorld.mOblivionRuntimeState) return 0;
        const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
        const auto found = values.find("infamy");
        if (found == values.end()) return 0;
        const double integer = std::trunc(found->second);
        if (!std::isfinite(integer) || integer < -0x1p63 || integer >= 0x1p63)
            throw ObScript::RuntimeError("OBSV117", "Legacy Player counter cannot fit int64 storage", "getpcinfamy");
        return static_cast<std::int64_t>(integer);
    }

    bool OblivionScriptManager::playerIsMurderer() const
    {
        if (!mWorld.mOblivionRuntimeState) return false;
        const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
        const auto found = values.find(std::string(ESM4::PlayerMurdererKey));
        // Previous fork saves did not record this flag and always queried false.
        return found != values.end() && ESM4::playerMurdererValue(found->second);
    }

    void OblivionScriptManager::notifyPlayerMurder()
    {
        requireMutableRuntime();
        const auto next = ESM4::recordPlayerMurder({ playerIsMurderer(), playerMiscStat(32) });
        if (!mWorld.mOblivionRuntimeState)
            mWorld.mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(mWorld.captureOblivionRuntimeState());
        auto values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
        values[std::string(ESM4::PlayerMurdererKey)] = next.mMurderer ? 1.0 : 0.0;
        values[ESM4::playerMiscStatKey(32)] = next.mMurders;
        mWorld.mOblivionRuntimeState->mPlayer.mActorValues.swap(values);
    }

    std::uint32_t OblivionScriptManager::playerMiscStat(std::int64_t index) const
    {
        const auto key = ESM4::playerMiscStatKey(index);
        if (!mWorld.mOblivionRuntimeState) return 0;
        const auto& values = mWorld.mOblivionRuntimeState->mPlayer.mActorValues;
        const auto found = values.find(key);
        return found == values.end() ? 0 : ESM4::playerMiscStatValue(found->second);
    }

    bool OblivionScriptManager::hasTalkedToPlayer(const ESM::FormKey& actor) const
    {
        const auto* state = referenceState(ESM4::runtimeReferenceKey(actor));
        if (!state) return false;
        const auto found = state->mCustomState.find("native.dialogue.talked_to_player");
        if (found == state->mCustomState.end()) return false;
        return std::get<bool>(found->second);
    }

    void OblivionScriptManager::markTalkedToPlayer(const ESM::FormKey& actor)
    {
        requireMutableRuntime();
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto base = mWorld.getOblivionReferenceBaseKey(key);
        if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base)))
            throw std::invalid_argument("Native dialogue history requires an actor reference");
        auto* state = referenceState(key);
        if (!state)
            throw std::invalid_argument("Native dialogue actor has no reference state");
        state->mCustomState["native.dialogue.talked_to_player"] = true;
    }

    bool OblivionScriptManager::hasSpokenDialogueInfo(const ESM::FormKey& info) const
    {
        return mSpokenDialogueInfos.contains(info);
    }

    void OblivionScriptManager::markSpokenDialogueInfo(const ESM::FormKey& info)
    {
        requireMutableRuntime();
        if (!mStore.search<ESM4::DialogInfo>(info))
            throw std::invalid_argument("Spoken dialogue history requires a winning INFO: " + info.serialize());
        mSpokenDialogueInfos.insert(info);
    }

    void OblivionScriptManager::capture(ESM4::RuntimeState& state) const
    {
        state.mVersion = ESM4::CurrentRuntimeStateVersion;
        state.mScriptEventSequence = mSequence;
        state.mSpokenDialogueInfos = mSpokenDialogueInfos;
        state.mScriptInstances.clear();
        for (const auto& [key, instance] : mInstances)
        {
            ESM4::RuntimeScriptInstance saved;
            saved.mUnit = key.mUnit;
            saved.mContext = key.mContext;
            saved.mOnLoadFired = instance.mOnLoadFired;
            saved.mTimedEffect = instance.mTimedEffect;
            for (const ObScript::Value& value : instance.mLocals)
                saved.mLocals.push_back(saveValue(value));
            state.mScriptInstances.push_back(std::move(saved));
        }
        state.mQuests.clear();
        for (const auto& [_, quest] : mQuests)
            state.mQuests.push_back(quest);
    }

    struct OblivionScriptManager::PreparedRestore::Impl
    {
        OblivionScriptManager* mTarget;
        decltype(OblivionScriptManager::mConversations) mConversations;
        std::map<InstanceKey, Instance> mInstances;
        std::map<ESM::FormKey, ESM4::RuntimeQuestState> mQuests;
        std::set<ESM::FormKey> mSpokenDialogueInfos;
        std::set<ESM::FormKey> mEffectVisualOwners;
        std::vector<std::string> mTrace;
        std::string mMessage;
        std::uint64_t mSequence;
    };

    OblivionScriptManager::PreparedRestore::PreparedRestore(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionScriptManager::PreparedRestore::~PreparedRestore() = default;
    OblivionScriptManager::PreparedRestore::PreparedRestore(PreparedRestore&&) noexcept = default;
    OblivionScriptManager::PreparedRestore&
    OblivionScriptManager::PreparedRestore::operator=(PreparedRestore&&) noexcept = default;

    bool OblivionScriptManager::PreparedRestore::commit() noexcept
    {
        if (!mImpl || !mImpl->mTarget)
            return false;
        auto& target = *mImpl->mTarget;
        if (target.mRetainedRuntime && !target.mRetainedRuntime->mDetached)
            return false;
        target.mItemTransferIdentity.reset();
        target.mInstances.swap(mImpl->mInstances);
        target.mQuests.swap(mImpl->mQuests);
        target.mSpokenDialogueInfos.swap(mImpl->mSpokenDialogueInfos);
        target.mPlayerModelVisuals.clear();
        target.mEffectVisualOwners.swap(mImpl->mEffectVisualOwners);
        target.mEffectVisualSceneReset = true;
        target.mTrace.swap(mImpl->mTrace);
        target.mSequence = mImpl->mSequence;
        target.mObjectUpdate = 0;
        target.mNativeSpeech.clear();
        target.mConversations.swap(mImpl->mConversations);
        target.mPendingPlayerGreeting = {};
        target.mMessageBoxOwner = {};
        target.mDiagnosedVoiceTopics.clear();
        mImpl->mTarget = nullptr;
        // Logging cannot veto a completed state replacement.
        try { Log(Debug::Info) << "M7 ObScript: " << mImpl->mMessage; }
        catch (...) {}
        return true;
    }

    OblivionScriptManager::PreparedRestore OblivionScriptManager::prepareRestore(const ESM4::RuntimeState& state)
    {
        auto plan = std::make_unique<PreparedRestore::Impl>();
        plan->mTarget = this;
        plan->mSequence = state.mScriptEventSequence;
        for (const auto& key : state.mPlayerScriptedAbilities)
        {
            const auto* spell = mStore.search<ESM4::Spell>(key);
            if (!spell || !supportsScriptedAbility(*spell))
                throw std::invalid_argument("Missing or incompatible scripted ability: " + key.serialize());
        }
        for (const auto& [key, known] : state.mPlayerSpellOverrides)
        {
            const auto* spell = mStore.search<ESM4::Spell>(key);
            if (!spell || !isPlayerSpellbookEntry(*spell))
                throw std::invalid_argument("Missing or incompatible player spell: " + key.serialize());
        }
        for (const auto& reference : state.mReferences)
        {
            validateEffectVisualState(reference, mStore);
            for (auto it = reference.mCustomState.lower_bound(OblivionHealthAbilityPrefix);
                it != reference.mCustomState.end() && it->first.starts_with(OblivionHealthAbilityPrefix); ++it)
            {
                const auto key = ESM::FormKey::deserialize(std::string_view(it->first).substr(OblivionHealthAbilityPrefix.size()));
                const auto* spell = mStore.search<ESM4::Spell>(key);
                const auto health = spell ? resolveOblivionHealthAbility(*spell) : std::nullopt;
                const auto* restore = std::get_if<double>(&it->second);
                if (!health || !restore || *restore != health->mRestorePerSecond)
                    throw std::invalid_argument("Missing or incompatible Health ability: " + key.serialize());
            }
            for (auto it = reference.mCustomState.lower_bound(OblivionMagicWeaknessAbilityPrefix);
                it != reference.mCustomState.end() && it->first.starts_with(OblivionMagicWeaknessAbilityPrefix); ++it)
            {
                const auto key = ESM::FormKey::deserialize(
                    std::string_view(it->first).substr(OblivionMagicWeaknessAbilityPrefix.size()));
                const auto* spell = mStore.search<ESM4::Spell>(key);
                const auto weakness = spell ? resolveOblivionMagicWeaknessAbility(*spell) : std::nullopt;
                const auto* damage = std::get_if<double>(&it->second);
                if (!weakness || !damage || *damage != weakness->mDamagePerSecond)
                    throw std::invalid_argument("Missing or incompatible magic weakness: " + key.serialize());
            }
            if (auto it = reference.mCustomState.find("obscript.conversation"); it != reference.mCustomState.end())
                plan->mConversations.emplace(reference.mKey, Conversation::decode(std::get<std::string>(it->second)));
            if (std::any_of(reference.mCustomState.begin(), reference.mCustomState.end(),
                    [](const auto& entry) { return hasEffectVisual(entry.first); }))
                plan->mEffectVisualOwners.insert(reference.mKey);
        }
        if (state.mVersion < 64 && !state.mSpokenDialogueInfos.empty())
            throw std::invalid_argument("Spoken dialogue history requires runtime schema64");
        for (const auto& info : state.mSpokenDialogueInfos)
        {
            if (!mStore.search<ESM4::DialogInfo>(info))
                throw std::invalid_argument("TES4 restored spoken history is not a winning INFO: " + info.serialize());
            plan->mSpokenDialogueInfos.insert(info);
        }
        // Omitted legacy quests restart from winning content defaults, never
        // from the previous live world's completed stages.
        for (const ESM4::Quest& record : mStore.get<ESM4::Quest>())
        {
            ESM4::RuntimeQuestState quest;
            quest.mQuest = record.mFormKey;
            quest.mRunning = (record.mData.flags & ESM4::Quest::Flag_StartGameEnabled) != 0;
            plan->mQuests.emplace(quest.mQuest, std::move(quest));
        }
        std::map<ESM::FormKey, std::string> inventoryPrograms;
        const auto inventoryProgramsFor = [&](const auto& inventory) {
            for (const auto& item : inventory)
            {
                if (item.mScriptOwner.isNull()) continue;
                const auto base = mBaseScripts.find(item.mBase);
                if (base == mBaseScripts.end())
                    throw std::invalid_argument("Saved inventory script item has no winning script");
                inventoryPrograms.emplace(item.mScriptOwner, base->second->mUnit.serialize());
            }
        };
        inventoryProgramsFor(state.mPlayer.mInventory);
        for (const auto& reference : state.mReferences) inventoryProgramsFor(reference.mInventory);
        for (const auto& [actor, abilities] : state.mNativeBoundAbilities)
            for (const auto& ability : abilities) inventoryProgramsFor(ability.mDisplacedEquipment);
        std::set<std::string, std::less<>> savedPlugins;
        for (const auto& content : state.mContent)
            savedPlugins.insert(ESM::normalizePluginName(content.mPlugin));
        for (const ESM4::RuntimeScriptInstance& saved : state.mScriptInstances)
        {
            std::shared_ptr<const ObScript::Program> previousProgram;
            auto winning = mProgramsByUnit.find(saved.mUnit);
            if (winning == mProgramsByUnit.end() && !savedPlugins.empty())
            {
                const auto separator = saved.mUnit.find('@');
                const auto key = ESM::FormKey::deserialize(saved.mUnit.substr(0, separator));
                const auto replacement = mScripts.find(key);
                const auto* history = mStore.getFormKeyIndex().history(key);
                if (replacement != mScripts.end() && history && !savedPlugins.contains(history->back().mWinningPlugin))
                {
                    const auto previous = std::find_if(history->rbegin(), history->rend(), [&](const auto& revision) {
                        return savedPlugins.contains(revision.mWinningPlugin);
                    });
                    if (previous != history->rend() && !previous->mDeleted)
                    {
                        if (const auto* script = mStore.findOverriddenOblivionScript(key, previous->mWinningPlugin))
                        {
                            ObScript::Corpus corpus;
                            corpus.add(*script, previous->mWinningPlugin);
                            corpus.finalize();
                            for (const auto& unit : corpus.units())
                            {
                                if (unit.mId.serialize() != saved.mUnit
                                    || unit.mId.mContext != replacement->second->mUnit.mContext)
                                    continue;
                                previousProgram = mCache.compile(unit).mProgram;
                                if (previousProgram)
                                    winning = mProgramsByUnit.find(replacement->second->mUnit.serialize());
                                break;
                            }
                        }
                    }
                }
            }
            if (winning == mProgramsByUnit.end())
                throw std::invalid_argument("TES4 restored script has no compiled winning unit: " + saved.mUnit);
            const auto& program = *winning->second;
            if (saved.mContext.isDynamic() && saved.mContext.mNamespace == "inventory-script")
            {
                const auto source = inventoryPrograms.find(saved.mContext);
                if (source == inventoryPrograms.end() || source->second != winning->first)
                    throw std::invalid_argument("Saved inventory script unit no longer matches its actual item");
            }
            if (saved.mContext.isNull())
                throw std::invalid_argument("TES4 restored script has a null context: " + saved.mUnit);
            const auto& oldLocals = previousProgram ? previousProgram->mLocals : program.mLocals;
            if (!saved.mLocals.empty() && saved.mLocals.size() != oldLocals.size())
                throw std::invalid_argument("TES4 restored script local layout does not match Program: " + saved.mUnit);
            Instance instance;
            instance.mOnLoadFired = saved.mOnLoadFired;
            if (const auto& timed = saved.mTimedEffect)
            {
                const auto* spell = mStore.search<ESM4::Spell>(timed->mSource);
                const ESM4::SpellEffect* effect = nullptr;
                if (spell && program.mUnit.mOwner == sSummonHaskillScript
                    && saved.mContext == state.mPlayer.mReference && supportsSummonHaskill())
                    effect = resolveOblivionSummonHaskill(*spell);
                if (spell && program.mUnit.mOwner == sHerdirTortureScript && supportsHerdirTorture()
                    && std::ranges::find(state.mNativeActorValues, saved.mContext, &ESM4::RuntimeActorValues::mActor)
                        != state.mNativeActorValues.end())
                    effect = resolveOblivionHerdirTorture(*spell);
                if (spell && program.mUnit.mOwner == sXeddefenEmbraceScript && supportsXeddefenEmbrace()
                    && std::ranges::find(state.mNativeActorValues, saved.mContext, &ESM4::RuntimeActorValues::mActor)
                        != state.mNativeActorValues.end())
                    effect = resolveOblivionXeddefenEmbraceScript(*spell);
                if (program.mUnit.mOwner == sVoiceOfSheogorathScript && supportsVoiceOfSheogorath()
                    && std::ranges::find(state.mNativeActorValues, saved.mContext, &ESM4::RuntimeActorValues::mActor)
                        != state.mNativeActorValues.end())
                    if (const auto* enchantment = mStore.search<ESM4::Enchantment>(timed->mSource))
                        effect = resolveOblivionVoiceOfSheogorath(*enchantment);
                if (!effect || saved.mLocals.size() != oldLocals.size()
                    || !(timed->mRemainingSeconds >= 0 && timed->mRemainingSeconds <= effect->mDuration))
                    throw std::invalid_argument("Saved timed script effect no longer matches its spell");
                instance.mTimedEffect = timed;
            }
            instance.mLocals = ObScript::VirtualMachine::makeLocals(program);
            for (std::size_t i = 0; i < saved.mLocals.size(); ++i)
            {
                ObScript::Value value = loadValue(saved.mLocals[i]);
                // M7 development saves represented null refs as empty strings.
                if (oldLocals[i].mType == ObScript::VariableType::Reference)
                {
                    // Earlier saves stringified Set ref To 0 as an editor ID.
                    if (auto* name = std::get_if<std::string>(&value); name && *name == "0")
                        value = ObScript::ReferenceValue{};
                    value = ObScript::convert(std::move(value), ObScript::ValueType::Reference);
                }
                else if (std::holds_alternative<std::string>(value)
                    || std::holds_alternative<ObScript::ReferenceValue>(value)
                    || (std::holds_alternative<double>(value) && !std::isfinite(std::get<double>(value))))
                    throw std::invalid_argument("TES4 restored numeric script local has the wrong value type: "
                        + saved.mUnit);
                if (!previousProgram)
                    instance.mLocals[i] = std::move(value);
                else if (const auto local = std::ranges::find(program.mLocals, oldLocals[i]); local != program.mLocals.end())
                    instance.mLocals[local - program.mLocals.begin()] = std::move(value);
            }
            if (!plan->mInstances.emplace(InstanceKey{winning->first, saved.mContext}, std::move(instance)).second)
                throw std::invalid_argument("Duplicate TES4 restored script instance: " + saved.mUnit);
        }
        std::set<ESM::FormKey> quests;
        for (const ESM4::RuntimeQuestState& quest : state.mQuests)
        {
            if (!plan->mQuests.contains(quest.mQuest))
                throw std::invalid_argument("TES4 restored quest is not a winning QUST: " + quest.mQuest.serialize());
            if (!quests.insert(quest.mQuest).second)
                throw std::invalid_argument("Duplicate TES4 restored quest: " + quest.mQuest.serialize());
            plan->mQuests.at(quest.mQuest) = quest;
        }
        plan->mMessage = "restore sequence=" + std::to_string(plan->mSequence)
            + " scripts=" + std::to_string(plan->mInstances.size()) + " quests=" + std::to_string(state.mQuests.size());
        plan->mTrace = mTrace;
        plan->mTrace.push_back(plan->mMessage);
        if (plan->mTrace.size() > 10000)
            plan->mTrace.erase(plan->mTrace.begin(), plan->mTrace.begin() + 1000);
        return PreparedRestore(std::move(plan));
    }

    void OblivionScriptManager::restore(const ESM4::RuntimeState& state)
    {
        requireMutableRuntime();
        auto plan = prepareRestore(state);
        plan.commit();
    }

    void OblivionScriptManager::trace(std::string value)
    {
        requireMutableRuntime();
        Log(Debug::Info) << "M7 ObScript: " << value;
        mTrace.push_back(std::move(value));
        if (mTrace.size() > 10000)
            mTrace.erase(mTrace.begin(), mTrace.begin() + 1000);
    }

    void OblivionScriptManager::recordDiagnostic(const ObScript::RuntimeDiagnostic& diagnostic)
    {
        requireMutableRuntime();
        mDiagnostics.push_back(diagnostic);
        if (auto* observation = mWorld.getOblivionObservation())
            observation->diagnostic(diagnostic.mMessage, diagnostic.mCode == "OBSV100");
        Log(Debug::Error) << "M7 ObScript diagnostic: code=" << diagnostic.mCode
                          << " sequence=" << diagnostic.mSequence << " event=" << diagnostic.mEvent
                          << " unit=" << diagnostic.mUnit.serialize() << " command=" << diagnostic.mCommand
                          << " message=" << diagnostic.mMessage;
    }

    void OblivionScriptManager::runScheduledEvents()
    {
        requireMutableRuntime();
        for (ScheduledEvent& event : mScheduledEvents)
        {
            if (event.mExecuted || event.mAt > mElapsed)
                continue;
            event.mExecuted = true;
            executeScheduledEvent(event);
            writeRuntimeReport();
        }
    }

    void OblivionScriptManager::executeScheduledEvent(const ScheduledEvent& event)
    {
        requireMutableRuntime();
        if (event.mWords.empty())
            return;
        const auto key = [&](std::size_t index) -> ESM::FormKey {
            if (index >= event.mWords.size())
                return {};
            if (Misc::StringUtils::ciEqual(event.mWords[index], "player"))
                return ESM::FormKey::dynamic("player", 1);
            if (event.mWords[index].starts_with("content:") || event.mWords[index].starts_with("dynamic:"))
                return ESM::FormKey::deserialize(event.mWords[index]);
            return mStore.findEsm4FormKey(event.mWords[index]).value_or(ESM::FormKey{});
        };
        const std::string kind = lower(event.mWords[0]);
        if (kind == "activate" && event.mWords.size() >= 2)
        {
            const ESM::FormKey targetKey = key(1);
            const ESM::FormKey actorKey
                = event.mWords.size() >= 3 ? key(2) : ESM::FormKey::dynamic("player", 1);
            const Ptr target = ptrFor(targetKey);
            const Ptr actor = ptrFor(actorKey);
            if (!dispatchObjectEvent(targetKey, "onactivate", actorKey) && !target.isEmpty())
                activateFromScript(targetKey, target, actor);
        }
        else if (kind == "event" && event.mWords.size() >= 3)
            dispatchObjectEvent(key(1), event.mWords[2], event.mWords.size() >= 4 ? key(3) : ESM::FormKey{});
        else if (kind == "setstage" && event.mWords.size() >= 3)
            setStage(key(1), std::stoi(event.mWords[2]));
        else if (kind == "dialogue" && event.mWords.size() >= 2)
            dispatchDialogueResult(key(1), event.mWords.size() >= 3 ? std::stoul(event.mWords[2]) : 0,
                event.mWords.size() >= 4 ? ptrFor(key(3)) : Ptr{});
        else if (kind == "effect" && event.mWords.size() >= 4)
            dispatchEffect(key(1), event.mWords[2], ptrFor(key(3)), event.mWords.size() >= 5 ? ptrFor(key(4)) : Ptr{});
        else if (kind == "command" && event.mWords.size() >= 3)
        {
            const ESM::FormKey targetKey = key(1);
            std::vector<ObScript::Value> arguments;
            for (std::size_t i = 3; i < event.mWords.size(); ++i)
            {
                char* end = nullptr;
                const double number = std::strtod(event.mWords[i].c_str(), &end);
                if (end != event.mWords[i].c_str() && *end == '\0')
                    arguments.emplace_back(number);
                else
                    arguments.emplace_back(event.mWords[i]);
            }
            ObScript::RuntimeContext context;
            context.mUnit.mOwner = targetKey;
            context.mUnit.mRevisionPlugin = "acceptance";
            context.mSelf = targetKey;
            context.mInstance = targetKey;
            context.mEvent = "acceptance";
            context.mSequence = ++mSequence;
            const auto result = call(event.mWords[2],
                ObScript::Value(ObScript::ReferenceValue{ targetKey, event.mWords[1] }), arguments, context, {});
            trace("acceptance-command actor=" + targetKey.serialize() + " name=" + event.mWords[2]
                + " result=" + ObScript::valueString(result));
        }
        else
            throw std::runtime_error("Invalid M7 scheduled event command " + kind);
        trace("acceptance-event command=" + kind);
    }

    void OblivionScriptManager::writeEffectShaderReport(std::ostream& report) const
    {
        std::size_t index = 0;
        for (const auto& owner : mEffectVisualOwners)
        {
            const auto* state = referenceState(owner);
            if (!state) continue;
            const Ptr ptr = liveEffectVisualOwner(mWorld, mResolver, owner);
            const auto* animation = ptr.isEmpty() || !mWorld.mRendering ? nullptr : mWorld.mRendering->getAnimation(ptr);
            const auto* model = animation ? animation->getObjectRoot() : nullptr;
            for (const auto& [name, value] : state->mCustomState)
            {
                if (!name.starts_with(ShaderAge)) continue;
                const auto suffix = std::string_view(name).substr(ShaderAge.size());
                const auto stats = model ? MWRender::inspectOblivionParticleShader(*model, suffix)
                                         : MWRender::OblivionParticleShaderStats{};
                report << (index++ ? "," : "") << "{\"owner\":\"" << jsonEscape(owner.serialize())
                    << "\",\"shader\":\"" << jsonEscape(suffix) << "\",\"instances\":" << stats.mInstances
                    << ",\"particles\":" << stats.mParticles << ",\"surface_triangles\":" << stats.mSurfaceTriangles << '}';
            }
        }
    }

    void OblivionScriptManager::writeRuntimeReport() const
    {
        if (mReportPath.empty())
            return;
        // Assemble the report before replacing the prior snapshot. Acceptance tooling may read this path while a
        // scheduled event is capturing live world state, and must never observe a transient zero-byte document.
        std::ostringstream report;
        report << "{\"schema_version\":1,\"compiled_units\":" << mCompiledUnits
            << ",\"compilation_failures\":" << mCompilationFailures << ",\"event_sequence\":" << mSequence
            << ",\"diagnostics\":[";
        for (std::size_t i = 0; i < mDiagnostics.size(); ++i)
        {
            if (i) report << ',';
            report << "{\"code\":\"" << jsonEscape(mDiagnostics[i].mCode) << "\",\"message\":\""
                << jsonEscape(mDiagnostics[i].mMessage) << "\",\"command\":\""
                << jsonEscape(mDiagnostics[i].mCommand) << "\",\"unit\":\""
                << jsonEscape(mDiagnostics[i].mUnit.serialize()) << "\",\"event\":\""
                << jsonEscape(mDiagnostics[i].mEvent) << "\",\"sequence\":" << mDiagnostics[i].mSequence << '}';
        }
        report << "],\"command_counts\":{";
        std::size_t index = 0;
        for (const auto& [name, count] : mCommandCounts)
            report << (index++ ? "," : "") << '"' << jsonEscape(name) << "\":" << count;
        report << "},\"trace\":[";
        for (std::size_t i = 0; i < mTrace.size(); ++i)
            report << (i ? "," : "") << '"' << jsonEscape(mTrace[i]) << '"';
        report << "],\"effect_shaders\":[";
        writeEffectShaderReport(report);
        report << "],\"runtime_state\":" << mWorld.captureOblivionRuntimeState().canonicalJson() << '}';

        const std::filesystem::path temporary = mReportPath.string() + ".tmp";
        {
            std::ofstream out(temporary, std::ios::trunc);
            if (!out)
                return;
            out << report.str();
        }
        std::error_code error;
        std::filesystem::rename(temporary, mReportPath, error);
        if (error)
            Log(Debug::Error) << "Failed to replace Oblivion runtime report " << mReportPath << ": "
                              << error.message();
    }
}
