#include <components/esm4/common.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm4/reader.hpp>
#include <components/esm4/readerutils.hpp>
#include <games/oblivion/rules/scriptreferenceangle.hpp>
#include <components/files/istreamptr.hpp>
#include <games/oblivion/obscript/compiler.hpp>
#include <games/oblivion/obscript/builtinreferences.hpp>
#include <games/oblivion/obscript/corpus.hpp>
#include <games/oblivion/obscript/lexer.hpp>
#include <games/oblivion/obscript/nativevariables.hpp>
#include <games/oblivion/obscript/parser.hpp>
#include <games/oblivion/obscript/scda.hpp>
#include <games/oblivion/obscript/vm.hpp>
#include <components/toutf8/toutf8.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    TEST(ObScriptBuiltinReferences, EventFiltersAndExpressionsUseTheSamePlayerInstance)
    {
        const auto self = ESM::FormKey::content("Oblivion.esm", 0x97a3b);
        const auto actor = ESM::FormKey::content("Oblivion.esm", 0x32a15);
        const auto player = ESM::FormKey::dynamic("player", 1);
        EXPECT_EQ(ObScript::builtinReferenceKey("PlAyEr", self, actor), player);
        EXPECT_NE(ObScript::builtinReferenceKey("player", self, actor), ESM::FormKey::content("Oblivion.esm", 7));
        EXPECT_EQ(ObScript::builtinReferenceKey("SELF", self, actor), self);
        EXPECT_EQ(ObScript::builtinReferenceKey("ThIs", self, actor), self);
        EXPECT_EQ(ObScript::builtinReferenceKey("ActionRef", self, actor), actor);
        EXPECT_EQ(ObScript::builtinReferenceKey("actionreference", self, actor), actor);
        EXPECT_FALSE(ObScript::builtinReferenceKey("PlayerOther", self, actor));
        EXPECT_EQ(ObScript::builtinReferenceKey("self", {}, {}), ESM::FormKey{});
    }

    TEST(ObScriptNativeVariables, ResolvesSparseNativeIdsByNameNotSourceOffset)
    {
        ESM4::ScriptDefinition definition;
        for (const auto& [index, name] : std::vector<std::pair<std::uint32_t, std::string>>{
                 { 14, "init" }, { 1, "convCount" }, { 25, "die" }, { 11, "uniqueIdle" } })
        {
            ESM4::ScriptLocalVariableData local{};
            local.index = index;
            local.variableName = name;
            definition.localVarData.push_back(local);
        }
        ObScript::Program program;
        for (const auto name : { "INIT", "convCount", "die", "uniqueIdle" })
        {
            program.mLocals.emplace_back();
            program.mLocals.back().mName = name;
        }
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 11), 3u);
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 14), 0u);
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 25), 2u);
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 1), 1u);
        for (const auto index : { -1, 0, 2, 99 })
            EXPECT_FALSE(ObScript::nativeLocalIndex(definition, program, index));
        std::reverse(program.mLocals.begin(), program.mLocals.end());
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 11), 0u);
        definition.localVarData.push_back(definition.localVarData.back());
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 11), 0u);
        definition.localVarData.back().variableName = "UNIQUEIDLE";
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 11), 0u);
        program.mLocals.push_back(program.mLocals.front());
        EXPECT_EQ(ObScript::nativeLocalIndex(definition, program, 11), 0u);
        definition.localVarData.back().variableName = "convCount";
        EXPECT_FALSE(ObScript::nativeLocalIndex(definition, program, 11));
        definition.localVarData.clear();
        EXPECT_FALSE(ObScript::nativeLocalIndex(definition, program, 1));
    }

    class TestRuntimeHost final : public ObScript::RuntimeHost
    {
    public:
        std::map<std::string, ObScript::Value, std::less<>> mExternal;
        std::map<std::pair<std::string, std::string>, ObScript::Value> mMembers;
        std::vector<std::string> mCalls;
        std::vector<std::vector<ObScript::Value>> mArguments;
        std::function<void(const ObScript::RuntimeContext&)> mOnNested;

        ObScript::Value resolveName(std::string_view name, const ObScript::RuntimeContext&) override
        {
            if (const auto found = mExternal.find(name); found != mExternal.end())
                return found->second;
            return ObScript::ReferenceValue{ ESM::FormKey::content("memory.esm", 2), std::string(name) };
        }

        ObScript::Value loadMember(
            const ObScript::Value& target, std::string_view name, const ObScript::RuntimeContext&) override
        {
            const auto key = std::pair(ObScript::valueString(target), std::string(name));
            if (const auto found = mMembers.find(key); found != mMembers.end())
                return found->second;
            return std::int64_t{};
        }

        void storeExternal(
            std::string_view name, const ObScript::Value& value, const ObScript::RuntimeContext&) override
        {
            mExternal[std::string(name)] = value;
        }

        void storeMember(const ObScript::Value& target, std::string_view name, const ObScript::Value& value,
            const ObScript::RuntimeContext&) override
        {
            mMembers[{ ObScript::valueString(target), std::string(name) }] = value;
        }

        ObScript::Value call(std::string_view name, const std::optional<ObScript::Value>& target,
            const std::vector<ObScript::Value>& arguments, const ObScript::RuntimeContext& context,
            const ObScript::SourceLocation&) override
        {
            mCalls.push_back(std::string(name));
            mArguments.push_back(arguments);
            if (name == "getsecondspassed" || name == "scripteffectelapsedseconds")
                return context.mSecondsPassed;
            if (name == "nested" && mOnNested)
            {
                mOnNested(context);
                return std::int64_t{};
            }
            if (name == "bump")
            {
                const auto key = std::pair(ObScript::valueString(*target), std::string("value"));
                mMembers[key] = ObScript::asInteger(mMembers[key]) + ObScript::asInteger(arguments.at(0));
                return std::int64_t{ 1 };
            }
            if (name == "unsupported")
                throw ObScript::RuntimeError("OBSV100", "unsupported test command", std::string(name));
            return std::int64_t{};
        }
    };

    template <class T>
    void append(std::vector<char>& result, const T& value)
    {
        const auto* begin = reinterpret_cast<const char*>(&value);
        result.insert(result.end(), begin, begin + sizeof(value));
    }

    void appendSubRecord(std::vector<char>& result, std::uint32_t type, const std::vector<char>& data)
    {
        append(result, type);
        append(result, static_cast<std::uint16_t>(data.size()));
        result.insert(result.end(), data.begin(), data.end());
    }

    template <class T>
    void appendSubRecord(std::vector<char>& result, std::uint32_t type, const T& data)
    {
        std::vector<char> bytes;
        append(bytes, data);
        appendSubRecord(result, type, bytes);
    }

    void appendRecord(std::vector<char>& result, std::uint32_t type, std::uint32_t id, const std::vector<char>& data)
    {
        append(result, type);
        append(result, static_cast<std::uint32_t>(data.size()));
        append(result, std::uint32_t{ 0 });
        append(result, id);
        append(result, std::uint32_t{ 0 });
        result.insert(result.end(), data.begin(), data.end());
    }

    std::vector<char> makePluginWithRepeatedScripts()
    {
        std::vector<char> result;
        std::vector<char> header;
        std::vector<char> hedr;
        append(hedr, 1.0f);
        append(hedr, std::int32_t{ 3 });
        append(hedr, std::uint32_t{ 0x800 });
        appendSubRecord(header, ESM::fourCC("HEDR"), hedr);
        appendRecord(result, ESM4::REC_TES4, 0, header);

        const std::string source = "begin gamemode\r\nreturn\r\nend\r\n";
        const std::vector<char> sourceBytes(source.begin(), source.end());
        const std::vector<char> bytecode{ 0x10, 0, 0, 0, 0x1e, 0, 0, 0, 0x11, 0, 0, 0 };
        ESM4::ScriptHeader scriptHeader{};
        scriptHeader.compiledSize = bytecode.size();
        scriptHeader.refCount = 1;
        const std::uint32_t reference = 0x42;

        std::vector<char> info;
        for (unsigned i = 0; i < 2; ++i)
        {
            appendSubRecord(info, ESM::fourCC("SCHR"), scriptHeader);
            appendSubRecord(info, ESM::fourCC("SCDA"), bytecode);
            appendSubRecord(info, ESM::fourCC("SCTX"), sourceBytes);
            appendSubRecord(info, ESM::fourCC("SCRO"), reference);
        }
        appendRecord(result, ESM4::REC_INFO, 0x1234, info);

        std::vector<char> quest;
        appendSubRecord(quest, ESM::fourCC("EDID"), std::vector<char>{ 'T', 'e', 's', 't', 'Q', 0 });
        const std::uint16_t stage = 20;
        appendSubRecord(quest, ESM::fourCC("INDX"), stage);
        for (unsigned i = 0; i < 2; ++i)
        {
            appendSubRecord(quest, ESM::fourCC("QSDT"), std::vector<char>{ 0 });
            appendSubRecord(quest, ESM::fourCC("SCHR"), scriptHeader);
            appendSubRecord(quest, ESM::fourCC("SCDA"), bytecode);
            appendSubRecord(quest, ESM::fourCC("SCTX"), sourceBytes);
            appendSubRecord(quest, ESM::fourCC("SCRO"), reference);
        }
        appendRecord(result, ESM4::REC_QUST, 0x2345, quest);
        return result;
    }

    struct LoadedEmbeddedScripts
    {
        ESM4::DialogInfo mInfo;
        ESM4::Quest mQuest;
    };

    LoadedEmbeddedScripts readEmbeddedScripts()
    {
        const std::vector<char> data = makePluginWithRepeatedScripts();
        auto stream = std::make_unique<std::stringstream>(
            std::string(data.begin(), data.end()), std::ios::in | std::ios::binary);
        const ToUTF8::StatelessUtf8Encoder encoder(ToUTF8::WINDOWS_1252);
        ESM4::Reader reader(std::move(stream), "memory.esm", nullptr, &encoder, true);
        LoadedEmbeddedScripts result;
        auto recordVisitor = [&](ESM4::Reader& value) {
            value.getRecordData();
            if (value.hdr().record.typeId == ESM4::REC_INFO)
                result.mInfo.load(value);
            else if (value.hdr().record.typeId == ESM4::REC_QUST)
                result.mQuest.load(value);
            else
                return false;
            return true;
        };
        ESM4::ReaderUtils::readAll(reader, recordVisitor, [](ESM4::Reader&) {});
        return result;
    }

    ObScript::ScriptUnit makeUnit(std::uint32_t ordinal, std::string source)
    {
        ObScript::ScriptUnit result;
        result.mId.mOwner = ESM::FormKey::content("memory.esm", 0x1234);
        result.mId.mRevisionPlugin = "memory.esm";
        result.mId.mContext = ObScript::ExecutionContext::DialogueResult;
        result.mId.mOrdinal = ordinal;
        result.mDefinition.scriptSource = source;
        result.mDefinition.sourceData = std::vector<std::uint8_t>(source.begin(), source.end());
        return result;
    }

    TEST(ObScriptStaticCalls, inventoriesConditionsAndCommandsWithoutExecutingThem)
    {
        const auto unit = makeUnit(0, "begin gamemode\n"
            "if player.GetDead == 0\n"
            "player.StartCombat target\n"
            "endif\n"
            "end\n"
            "begin OnHit player\n"
            "StopCombat\n"
            "end\n");
        const auto compiled = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        ASSERT_TRUE(compiled.mProgram);
        const auto before = ObScript::canonical(*compiled.mProgram);
        const auto calls = ObScript::collectStaticCalls(*compiled.mProgram);
        ASSERT_EQ(calls.size(), 3u);
        EXPECT_EQ(calls[0].mName, "getdead");
        EXPECT_EQ(calls[0].mLocation.mLine, 2u);
        EXPECT_EQ(calls[0].mArgumentCount, 0u);
        EXPECT_TRUE(calls[0].mMemberCall);
        EXPECT_EQ(calls[1].mName, "startcombat");
        EXPECT_EQ(calls[1].mLocation.mLine, 3u);
        EXPECT_EQ(calls[1].mArgumentCount, 1u);
        EXPECT_TRUE(calls[1].mMemberCall);
        EXPECT_EQ(calls[0].mEntryPoint, calls[1].mEntryPoint);
        EXPECT_LT(calls[0].mInstruction, calls[1].mInstruction);
        EXPECT_EQ(calls[2].mName, "stopcombat");
        EXPECT_EQ(calls[2].mLocation.mLine, 7u);
        EXPECT_FALSE(calls[2].mMemberCall);
        EXPECT_NE(calls[1].mEntryPoint, calls[2].mEntryPoint);
        const auto& hit = compiled.mProgram->mEntryPoints.at(calls[2].mEntryPoint);
        // Event spelling is retained by the compiler; runtime filters are
        // case-folded independently. The inventory must not rewrite either.
        EXPECT_EQ(hit.mEvent, "OnHit");
        EXPECT_EQ(hit.mRuntimeArguments, std::vector<std::string>{ "player" });
        EXPECT_EQ(ObScript::canonical(*compiled.mProgram), before);
        EXPECT_EQ(ObScript::collectStaticCalls(*compiled.mProgram), calls);
    }

    TEST(ObScriptStaticCalls, compilesTheCryptCombatCommandsWithTheirNativeOperands)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "begin gamemode\nNightMotherRef.StopCombat MathieuRef\nMathieuRef.StartCombat VictimRef\nend\n"));
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        ASSERT_TRUE(compiled.mProgram);
        const auto calls = ObScript::collectStaticCalls(*compiled.mProgram);
        ASSERT_EQ(calls.size(), 2u);
        EXPECT_TRUE(calls[0].mMemberCall);
        EXPECT_EQ(calls[0].mArgumentCount, 0u);
        EXPECT_TRUE(calls[1].mMemberCall);
        EXPECT_EQ(calls[1].mArgumentCount, 1u);

        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto report = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{ "stopcombat", "startcombat" }));
        ASSERT_EQ(host.mArguments.size(), 2u);
        EXPECT_TRUE(host.mArguments[0].empty());
        ASSERT_EQ(host.mArguments[1].size(), 1u);
    }

    TEST(ObScriptStaticCalls, doesNotTreatCommentsStringsOrQuestMembersAsCommands)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "begin gamemode\n"
            "; player.Kill\n"
            "MessageBox \"StartCombat StopCombat\"\n"
            "set arena.FightOver to 1\n"
            "end\n"));
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        ASSERT_TRUE(compiled.mProgram);
        const auto calls = ObScript::collectStaticCalls(*compiled.mProgram);
        ASSERT_EQ(calls.size(), 1u);
        EXPECT_EQ(calls[0].mName, "messagebox");
        EXPECT_EQ(calls[0].mLocation.mLine, 3u);
        EXPECT_EQ(calls[0].mArgumentCount, 1u);
    }

    TEST(ObScriptStaticCalls, retainsAliasesDuplicateSitesAndUntakenBranches)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "begin gamemode\n"
            "if 0\n"
            "player.scaonactor\n"
            "player.StopCombatAlarmOnActor\n"
            "player.scaonactor\n"
            "endif\n"
            "end\n"));
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        ASSERT_TRUE(compiled.mProgram);
        const auto calls = ObScript::collectStaticCalls(*compiled.mProgram);
        ASSERT_EQ(calls.size(), 3u);
        EXPECT_EQ(calls[0].mName, "scaonactor");
        EXPECT_EQ(calls[1].mName, "stopcombatalarmonactor");
        EXPECT_EQ(calls[2].mName, "scaonactor");
        EXPECT_NE(calls[0].mInstruction, calls[2].mInstruction);
        // Static inventory deliberately includes these calls, but running the
        // event does not. Never interpret the inventory as runtime coverage.
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto report = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_TRUE(host.mCalls.empty());
    }

    TEST(ObScriptStaticCalls, emptyProgramAndLocalArithmeticHaveNoDependencies)
    {
        EXPECT_TRUE(ObScript::collectStaticCalls(ObScript::Program{}).empty());
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "short value\nbegin gamemode\nset value to 1 + 2\nend\n"));
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        ASSERT_TRUE(compiled.mProgram);
        EXPECT_TRUE(ObScript::collectStaticCalls(*compiled.mProgram).empty());
    }

    TEST(ObScriptFrontend, whitespaceAndLineEndingsDoNotChangeAstOrIr)
    {
        const std::vector<std::string> sources{
            "scn Test\nshort count\nbegin GameMode\nset count to 1 + 2 * 3\nif GetDisabled == 0\nEnable\nendif\nend\n",
            "\r\nscn Test ; comment\r\n\tshort\tcount\r\nbegin GameMode\r\n"
            " set count to (1 + (2 * 3))\r\nif GetDisabled==0\r\n Enable\r\nendif\r\nend\r\n",
        };
        const ObScript::Script first = ObScript::Parser{}.parse(sources[0]);
        const ObScript::Script second = ObScript::Parser{}.parse(sources[1]);
        EXPECT_EQ(ObScript::canonical(first), ObScript::canonical(second));

        ObScript::ScriptUnitId id;
        id.mOwner = ESM::FormKey::content("memory.esm", 1);
        id.mRevisionPlugin = "memory.esm";
        const ObScript::Program firstProgram = ObScript::Compiler{}.compile(id, first);
        const ObScript::Program secondProgram = ObScript::Compiler{}.compile(id, second);
        EXPECT_EQ(ObScript::canonical(firstProgram), ObScript::canonical(secondProgram));
        EXPECT_EQ(ObScript::fingerprint(ObScript::canonical(first)), "fnv1a64:19eaf376f5f36ea7");
        EXPECT_EQ(ObScript::fingerprint(ObScript::canonical(firstProgram)), "fnv1a64:94e1c309fb0c1d26");
    }

    TEST(ObScriptVm, executesTypedLocalsControlFlowAndImmediateHostMutation)
    {
        const ObScript::Script script = ObScript::Parser{}.parse(R"(
scn VmTest
short count
float elapsed
begin GameMode
set count to 1.9
set elapsed to count + 0.5
set globalValue to 10
if globalValue == 10
  target.Set value to 7
  target.bump 2
endif
end
)");
        ObScript::ScriptUnitId id;
        id.mOwner = ESM::FormKey::content("memory.esm", 1);
        id.mRevisionPlugin = "memory.esm";
        const ObScript::Program program = ObScript::Compiler{}.compile(id, script);
        std::vector<ObScript::Value> locals = ObScript::VirtualMachine::makeLocals(program);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = id;
        context.mEvent = "gamemode";
        const ObScript::ExecutionReport report
            = ObScript::VirtualMachine{}.execute(program, program.mEntryPoints.at(0), locals, host, context);
        ASSERT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_EQ(ObScript::asInteger(locals.at(0)), 1);
        EXPECT_DOUBLE_EQ(ObScript::asNumber(locals.at(1)), 1.5);
        EXPECT_EQ(ObScript::asInteger(host.mExternal.at("globalvalue")), 10);
        ASSERT_EQ(host.mMembers.size(), 1);
        EXPECT_EQ(ObScript::asInteger(host.mMembers.begin()->second), 9);
        ASSERT_EQ(host.mCalls.size(), 1);
        EXPECT_EQ(host.mCalls[0], "bump");
    }

    TEST(ObScriptVm, reportsHostFailuresWithStableProgramContext)
    {
        const ObScript::Script script
            = ObScript::Parser{}.parse("scn VmTest\nbegin OnActivate\nunsupported\nend\n");
        ObScript::ScriptUnitId id;
        id.mOwner = ESM::FormKey::content("memory.esm", 3);
        id.mRevisionPlugin = "memory.esm";
        const ObScript::Program program = ObScript::Compiler{}.compile(id, script);
        std::vector<ObScript::Value> locals = ObScript::VirtualMachine::makeLocals(program);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = id;
        context.mEvent = "onactivate";
        context.mSequence = 42;
        const ObScript::ExecutionReport report
            = ObScript::VirtualMachine{}.execute(program, program.mEntryPoints.at(0), locals, host, context);
        ASSERT_FALSE(report.mCompleted);
        ASSERT_EQ(report.mDiagnostics.size(), 1);
        EXPECT_EQ(report.mDiagnostics[0].mCode, "OBSV100");
        EXPECT_EQ(report.mDiagnostics[0].mCommand, "unsupported");
        EXPECT_EQ(report.mDiagnostics[0].mSequence, 42);
        EXPECT_EQ(report.mDiagnostics[0].mUnit, id);
    }

    TEST(ObScriptVm, compilesDisjunctionsBeforeConjunctionsUnlessParenthesized)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(8, R"(
        begin gamemode
            if 1 || 0 && 0
                player.bump 1
            endif
            if 0 && 0 || 1
                player.bump 2
            endif
            if (0 && 0) || 1
                player.bump 3
            endif
        end
        )"));
        ASSERT_TRUE(compiled.mProgram);
        TestRuntimeHost host;
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        auto report = ObScript::VirtualMachine{}.execute(*compiled.mProgram, compiled.mProgram->mEntryPoints.front(),
            locals, host, {});
        ASSERT_TRUE(report.mCompleted);
        EXPECT_EQ(host.mArguments, (std::vector<std::vector<ObScript::Value>>{{std::int64_t(3)}}));
    }

    TEST(ObScriptVm, commandStatementsPassSignedArgumentsAndPreserveExpressionSubtraction)
    {
        const auto unit = makeUnit(8,
            "short amount\nbegin gamemode\nset amount to 4 - 5\n"
            "SetSceneIsComplex -1\nplayer.bump -2\nCapture 8 -3 -0.5 (amount - 2)\n"
            "player.bump amount\nend\n");
        const auto compiled = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(result.mCompleted);
        EXPECT_TRUE(result.mDiagnostics.empty());
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{"setsceneiscomplex", "bump", "capture", "bump"}));
        ASSERT_EQ(host.mArguments.size(), 4u);
        EXPECT_EQ(host.mArguments[0], (std::vector<ObScript::Value>{std::int64_t(-1)}));
        EXPECT_EQ(host.mArguments[1], (std::vector<ObScript::Value>{std::int64_t(-2)}));
        EXPECT_EQ(host.mArguments[2], (std::vector<ObScript::Value>{std::int64_t(8), std::int64_t(-3),
            -0.5, std::int64_t(-3)}));
        EXPECT_EQ(host.mArguments[3], (std::vector<ObScript::Value>{std::int64_t(-1)}));
    }

    TEST(ObScriptVm, baseObjectIdentityNamesResolveRecordsWhileReferenceLocalsRetainTheirValues)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(9,
            "ref argument\nbegin gamemode\nset argument to Player\n"
            "GetIsID Player\nPlayer.GetIsID argument\nPlayer.GetIsReference Player\n"
            "GetIsID GetUnusualNPC\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        ASSERT_TRUE(compiled.mDiagnostics.empty());
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        const auto player = ObScript::ReferenceValue{ESM::FormKey::dynamic("player", 1), "player"};
        host.mExternal["player"] = player;
        ObScript::RuntimeContext context; context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(result.mCompleted);
        EXPECT_TRUE(result.mDiagnostics.empty());
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{"getisid", "getisid", "getisreference", "getisid"}));
        ASSERT_EQ(host.mArguments.size(), 4u);
        EXPECT_EQ(host.mArguments[0], (std::vector<ObScript::Value>{std::string("player")}));
        EXPECT_EQ(host.mArguments[1], (std::vector<ObScript::Value>{player}));
        EXPECT_EQ(host.mArguments[2], (std::vector<ObScript::Value>{player}));
        EXPECT_EQ(host.mArguments[3], (std::vector<ObScript::Value>{std::string("getunusualnpc")}));
    }

    TEST(ObScriptVm, actorCopyExpressionInvokesTheReferenceReturningCommand)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(9,
            "ref statue\nbegin onload\nset statue to player.CreateFullActorCopy\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "onload";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(result.mCompleted);
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{"createfullactorcopy"}));
    }

    TEST(ObScriptVm, effectTimerAccumulatesFractionalCommandResults)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "float timer\nbegin ScriptEffectUpdate\nset timer to timer + ScriptEffectElapsedSeconds\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        const auto& program = *compiled.mProgram;
        auto locals = ObScript::VirtualMachine::makeLocals(program);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mSecondsPassed = 0.25;
        for (int tick = 0; tick < 3; ++tick)
        {
            const auto result = ObScript::VirtualMachine{}.execute(
                program, program.mEntryPoints.front(), locals, host, context);
            ASSERT_TRUE(result.mCompleted);
            EXPECT_TRUE(result.mDiagnostics.empty());
        }
        EXPECT_EQ(ObScript::asNumber(locals.front()), 0.75);
    }

    TEST(ObScriptVm, questMemberTimerAccumulatesFractionalCommandResults)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(0,
            "float remaining\nlong ticks\nbegin gamemode\n"
            "set MyQuest.timer to ( MyQuest.timer + GetSecondsPassed )\n"
            "set remaining to -MyQuest.timer * 2\n"
            "set ticks to MyQuest.timer * 3\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        const auto& program = *compiled.mProgram;
        auto locals = ObScript::VirtualMachine::makeLocals(program);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mSecondsPassed = 0.25;
        for (int tick = 0; tick < 3; ++tick)
            ASSERT_TRUE(ObScript::VirtualMachine{}.execute(program, program.mEntryPoints.front(), locals, host, context)
                            .mCompleted);
        ASSERT_EQ(host.mMembers.size(), 1u);
        EXPECT_DOUBLE_EQ(std::get<double>(host.mMembers.begin()->second), 0.75);
        EXPECT_DOUBLE_EQ(std::get<double>(locals[0]), -1.5);
        EXPECT_EQ(std::get<std::int64_t>(locals[1]), 2);
    }

    TEST(ObScriptVm, queryPrefixesInReferenceAndVariableNamesDoNotInvokeCommands)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(9,
            "short result\nbegin gamemode\nIstirusBrolusRef.MoveTo Marker\n"
            "IstirusBrolusRef.EVP\nset result to MyQuest.isReady\nset result to GetSecondsPassed\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(result.mCompleted);
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{"moveto", "evp", "getsecondspassed"}));
    }

    TEST(ObScriptVm, speechFormOperandsResolveRecordsWithCollidingNumericLocals)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(13,
            "short Salutation\nlong SpeakerVoice\nref Choice\nbegin gamemode\n"
            "set Salutation to 1\nset SpeakerVoice to 2\nset Choice to OtherTopic\n"
            "Marker.Say Salutation 1 SpeakerVoice 1\n"
            "Marker.SayTo Player Choice 1 SpeakerVoice 1\nend\n"));
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        const ObScript::ReferenceValue topic{ESM::FormKey::content("memory.esm", 21), "salutation"};
        const ObScript::ReferenceValue voice{ESM::FormKey::content("memory.esm", 22), "speakervoice"};
        const ObScript::ReferenceValue choice{ESM::FormKey::content("memory.esm", 23), "othertopic"};
        const ObScript::ReferenceValue player{ESM::FormKey::dynamic("player", 1), "player"};
        host.mExternal["salutation"] = topic;
        host.mExternal["speakervoice"] = voice;
        host.mExternal["othertopic"] = choice;
        host.mExternal["player"] = player;
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(
            *compiled.mProgram, compiled.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(result.mCompleted);
        EXPECT_TRUE(result.mDiagnostics.empty());
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{"say", "sayto"}));
        ASSERT_EQ(host.mArguments.size(), 2u);
        EXPECT_EQ(host.mArguments[0], (std::vector<ObScript::Value>{topic, std::int64_t(1), voice, std::int64_t(1)}));
        EXPECT_EQ(host.mArguments[1],
            (std::vector<ObScript::Value>{player, choice, std::int64_t(1), voice, std::int64_t(1)}));
        EXPECT_EQ(locals[0], ObScript::Value(std::int64_t(1)));
        EXPECT_EQ(locals[1], ObScript::Value(std::int64_t(2)));
    }

    TEST(ObScriptVm, actorValueParametersDoNotResolveCollidingRecords)
    {
        const std::vector<std::string> commands{"GetAV", "GetActorValue", "GetBaseAV", "GetBaseActorValue",
            "SetAV", "SetActorValue", "ModAV", "ModActorValue", "ForceAV", "ForceActorValue"};
        std::string source = "begin gamemode\n";
        for (std::size_t i = 0; i < commands.size(); ++i)
            source += (i % 2 ? "Player." : "") + commands[i] + " Confidence" + (i < 4 ? "\n" : " 50\n");
        source += "StartCombat Confidence\nend\n";
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(10, source));
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        const ObScript::ReferenceValue topic{ESM::FormKey::content("memory.esm", 0x2d70e), "confidence"};
        host.mExternal["confidence"] = topic;
        ObScript::RuntimeContext context; context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(result.mCompleted);
        EXPECT_TRUE(result.mDiagnostics.empty());
        ASSERT_EQ(host.mArguments.size(), commands.size() + 1);
        for (std::size_t i = 0; i < commands.size(); ++i)
        {
            SCOPED_TRACE(commands[i]);
            ASSERT_FALSE(host.mArguments[i].empty());
            EXPECT_EQ(host.mArguments[i][0], ObScript::Value(std::string("confidence")));
            if (i >= 4)
            {
                EXPECT_EQ(host.mArguments[i][1], ObScript::Value(std::int64_t(50)));
            }
        }
        EXPECT_EQ(host.mArguments.back(), (std::vector<ObScript::Value>{topic}));
    }

    TEST(ObScriptVm, transformAxesDoNotResolveCollidingRecords)
    {
        const auto compiled = ObScript::CompilationCache{}.compile(makeUnit(11,
            "begin gamemode\n"
            "if FithragaerRef.GetPos Z > 320\nendif\n"
            "if GetAngle Y > 0\nendif\n"
            "SetPos X -150\n"
            "FithragaerRef.SetAngle Z 90\n"
            "Rotate Z, -30\n"
            "end\n"));
        ASSERT_TRUE(compiled.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*compiled.mProgram);
        TestRuntimeHost host;
        host.mExternal["z"] = ObScript::ReferenceValue{ ESM::FormKey::content("oblivion.esm", 0x17d41c), "z" };
        ObScript::RuntimeContext context;
        context.mUnit = compiled.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto result = ObScript::VirtualMachine{}.execute(*compiled.mProgram,
            compiled.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(result.mCompleted);
        EXPECT_TRUE(result.mDiagnostics.empty());
        EXPECT_EQ(host.mCalls, (std::vector<std::string>{ "getpos", "getangle", "setpos", "setangle", "rotate" }));
        EXPECT_EQ(host.mArguments, (std::vector<std::vector<ObScript::Value>>{
            { std::string("z") }, { std::string("y") }, { std::string("x"), std::int64_t(-150) },
            { std::string("z"), std::int64_t(90) }, { std::string("z"), std::int64_t(-30) } }));
    }

    TEST(ObScriptVm, rotateIntegratesElapsedTimeAndWrapsAcrossEitherBoundary)
    {
        constexpr float quarterTurn = std::numbers::pi_v<float> / 2;
        EXPECT_NEAR(ESM4::advanceScriptReferenceAngle(0, 18, 5), quarterTurn, 1e-6);
        EXPECT_NEAR(ESM4::advanceScriptReferenceAngle(0, -30, 9), quarterTurn, 1e-6);
        EXPECT_NEAR(ESM4::advanceScriptReferenceAngle(3 * quarterTurn, 60, 3), quarterTurn, 1e-6);
    }

    TEST(ObScriptVm, nullReferenceLocalsCompareEqualToNumericZero)
    {
        const auto unit = makeUnit(7, "ref target\nbegin gamemode\nif target != 0 || target > 0 || 0 < target\nfail\nendif\nend");
        const auto result = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(result.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*result.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = result.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto report = ObScript::VirtualMachine{}.execute(*result.mProgram,
            result.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_TRUE(host.mCalls.empty());
    }

    TEST(ObScriptVm, boundReferenceOrdersAboveZeroInQuestSpeakerGuard)
    {
        const auto unit = makeUnit(7, "ref speaker\nbegin gamemode\nif speaker > 0 && 0 < speaker\nset observed to 1\nendif\nend");
        const auto result = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(result.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*result.mProgram);
        locals.at(0) = ObScript::ReferenceValue{ ESM::FormKey::dynamic("speaker", 1), {} };
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        const auto report = ObScript::VirtualMachine{}.execute(*result.mProgram,
            result.mProgram->mEntryPoints.front(), locals, host, context);
        EXPECT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_EQ(ObScript::asInteger(host.mExternal.at("observed")), 1);
    }

    TEST(ObScriptVm, clearingSpeakerWithZeroRemovesItsIdentity)
    {
        for (const ObScript::Value& zero : {ObScript::Value{std::int64_t(0)}, ObScript::Value{0.0}})
        {
            const auto cleared = ObScript::convert(zero, ObScript::ValueType::Reference);
            EXPECT_EQ(cleared, ObScript::Value{ObScript::ReferenceValue{}});
            EXPECT_FALSE(ObScript::asBoolean(cleared));
        }
    }

    TEST(ObScriptVm, nestedExecutionCompletesBeforeCallerResumes)
    {
        const auto parentUnit = makeUnit(8, "begin gamemode\nnested\nset observed to shared\nend");
        const auto childUnit = makeUnit(9, "begin onactivate\nset shared to 11\nend");
        const auto parent = ObScript::CompilationCache{}.compile(parentUnit);
        const auto child = ObScript::CompilationCache{}.compile(childUnit);
        ASSERT_TRUE(parent.mProgram);
        ASSERT_TRUE(child.mProgram);
        auto parentLocals = ObScript::VirtualMachine::makeLocals(*parent.mProgram);
        auto childLocals = ObScript::VirtualMachine::makeLocals(*child.mProgram);
        TestRuntimeHost host;
        ObScript::VirtualMachine vm;
        ObScript::ExecutionReport nestedReport;
        host.mOnNested = [&](const ObScript::RuntimeContext& parentContext) {
            ObScript::RuntimeContext childContext;
            childContext.mUnit = child.mProgram->mUnit;
            childContext.mEvent = "onactivate";
            childContext.mSequence = parentContext.mSequence + 1;
            childContext.mDepth = parentContext.mDepth + 1;
            nestedReport = vm.execute(*child.mProgram, child.mProgram->mEntryPoints.front(),
                childLocals, host, childContext);
        };
        ObScript::RuntimeContext context;
        context.mUnit = parent.mProgram->mUnit;
        context.mEvent = "gamemode";
        context.mSequence = 40;
        context.mDepth = 1;
        const auto report = vm.execute(*parent.mProgram,
            parent.mProgram->mEntryPoints.front(), parentLocals, host, context);
        ASSERT_TRUE(nestedReport.mCompleted);
        EXPECT_TRUE(nestedReport.mDiagnostics.empty());
        ASSERT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_EQ(ObScript::asInteger(host.mExternal.at("shared")), 11);
        EXPECT_EQ(ObScript::asInteger(host.mExternal.at("observed")), 11);
        ASSERT_EQ(host.mCalls.size(), 1);
        EXPECT_EQ(host.mCalls.front(), "nested");
    }

    TEST(ObScriptVm, integerBoundaryArithmeticIsDeterministic)
    {
        const auto unit = makeUnit(10, R"(
long value
long quotient
long remainder
begin gamemode
set value to 9223372036854775807
set value to value + 1
set quotient to value / -1
set remainder to value % -1
end
)");
        const auto result = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(result.mProgram);
        auto locals = ObScript::VirtualMachine::makeLocals(*result.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = result.mProgram->mUnit;
        context.mEvent = "gamemode";
        const auto report = ObScript::VirtualMachine{}.execute(*result.mProgram,
            result.mProgram->mEntryPoints.front(), locals, host, context);
        ASSERT_TRUE(report.mCompleted);
        EXPECT_TRUE(report.mDiagnostics.empty());
        EXPECT_EQ(ObScript::asInteger(locals.at(0)), std::numeric_limits<std::int64_t>::min());
        EXPECT_EQ(ObScript::asInteger(locals.at(1)), std::numeric_limits<std::int64_t>::min());
        EXPECT_EQ(ObScript::asInteger(locals.at(2)), 0);
        EXPECT_EQ(ObScript::asInteger(static_cast<double>(std::numeric_limits<std::int64_t>::max())),
            std::numeric_limits<std::int64_t>::max());
    }

    TEST(ObScriptFrontend, parsesVanillaLabelsReferencesAndControlFlowQuirks)
    {
        const ObScript::Script script = ObScript::Parser{}.parse(R"(
scn 1stScript
ref target
begin OnActivate, player
target.Set linkedTarget to player
if == 0
  Activate target
else if target.GetDisabled
  target.Enable
else
  return
endif
endif
end
)");
        ASSERT_EQ(script.mBlocks.size(), 1);
        ASSERT_EQ(script.mBlocks[0].mBody.size(), 3);
        EXPECT_EQ(script.mBlocks[0].mBody[0].mKind, ObScript::StatementKind::Set);
        EXPECT_EQ(script.mBlocks[0].mBody[1].mKind, ObScript::StatementKind::If);
        ASSERT_EQ(script.mBlocks[0].mBody[1].mClauses.size(), 3);
        EXPECT_EQ(script.mBlocks[0].mBody[1].mClauses[0].mCondition->mChildren[0].mKind,
            ObScript::ExpressionKind::Missing);
        EXPECT_EQ(script.mBlocks[0].mBody[2].mKind, ObScript::StatementKind::StrayKeyword);
    }

    TEST(ObScriptVm, KeepsElseIfGuardsAfterARedundantTopLevelEndIf)
    {
        const auto unit = makeUnit(7, R"(
short phase
begin gamemode
if phase == 2
    if phase == 0
        set phase to 9
    endif
endif
elseif phase == 3
    set phase to 4
elseif phase == 4
    set phase to 5
endif
end
)");
        const auto result = ObScript::CompilationCache{}.compile(unit);
        ASSERT_TRUE(result.mProgram);
        TestRuntimeHost host;
        ObScript::RuntimeContext context;
        context.mUnit = unit.mId;
        context.mEvent = "gamemode";
        for (const auto& [initial, expected] : std::array{std::pair{1, 1}, std::pair{2, 2},
                 std::pair{3, 4}, std::pair{4, 5}})
        {
            auto locals = ObScript::VirtualMachine::makeLocals(*result.mProgram);
            locals.at(0) = std::int64_t(initial);
            const auto execution = ObScript::VirtualMachine{}.execute(
                *result.mProgram, result.mProgram->mEntryPoints.front(), locals, host, context);
            ASSERT_TRUE(execution.mCompleted);
            EXPECT_EQ(ObScript::asInteger(locals.at(0)), expected);
        }
    }

    TEST(ObScriptFrontend, semanticAnalysisTypesLocalsAndRecordsCoverage)
    {
        const ObScript::Script script = ObScript::Parser{}.parse(R"(
scn Test
short count
float elapsed
ref target
begin GameMode
set count to 1.5
set elapsed to count + 0.25
if target.GetDisabled && GetSecondsPassed > 0
  target.Enable
endif
end
)");
        ObScript::ScriptUnitId id;
        id.mOwner = ESM::FormKey::content("memory.esm", 1);
        id.mRevisionPlugin = "memory.esm";
        ObScript::CoverageRegistry coverage;
        const ObScript::Program program = ObScript::Compiler(&coverage).compile(id, script);
        ASSERT_EQ(program.mLocals.size(), 3);
        ASSERT_EQ(program.mEntryPoints.size(), 1);
        EXPECT_NE(std::find_if(program.mEntryPoints[0].mCode.begin(), program.mEntryPoints[0].mCode.end(),
                      [](const ObScript::Instruction& value) {
                          return value.mOpcode == ObScript::OpCode::Convert
                              && value.mType == ObScript::ValueType::Short;
                      }),
            program.mEntryPoints[0].mCode.end());
        EXPECT_EQ(coverage.entries().at("getdisabled").mConditionUses, 1);
        EXPECT_EQ(coverage.entries().at("getsecondspassed").mConditionUses, 1);
        EXPECT_EQ(coverage.entries().at("enable").mCommandUses, 1);
    }

    TEST(ObScriptFrontend, diagnosticsAreStructuredAndDeterministic)
    {
        const std::string source = "scn Test\nbegin gamemode\nset (1 + 2) to 3\nend\n";
        const ObScript::ScriptUnit first = makeUnit(0, source);
        ObScript::CompilationCache cache;
        const ObScript::CompilationResult failed = cache.compile(first);
        ASSERT_EQ(failed.mDiagnostics.size(), 1);
        EXPECT_EQ(failed.mDiagnostics[0].mDiagnostic.mCode, "OBSS002");
        EXPECT_EQ(failed.mDiagnostics[0].mDiagnostic.mLocation.mLine, 3);
        const ObScript::CompilationResult cached = cache.compile(first);
        EXPECT_TRUE(cached.mCacheHit);
        EXPECT_EQ(cached.mDiagnostics[0].mDiagnostic, failed.mDiagnostics[0].mDiagnostic);
    }

    TEST(ObScriptFrontend, preservesVanillaDuplicateDeclarationsInSourceOrder)
    {
        const ObScript::Script script = ObScript::Parser{}.parse(
            "scn Test\nshort timer\nfloat timer\nbegin gamemode\nset timer to 1.5\nend\n");
        ObScript::ScriptUnitId id;
        id.mOwner = ESM::FormKey::content("memory.esm", 1);
        id.mRevisionPlugin = "memory.esm";
        const ObScript::Program program = ObScript::Compiler{}.compile(id, script);
        ASSERT_EQ(program.mLocals.size(), 2);
        EXPECT_EQ(program.mLocals[0].mType, ObScript::VariableType::Short);
        EXPECT_EQ(program.mLocals[1].mType, ObScript::VariableType::Float);
        EXPECT_EQ(program.mEntryPoints[0].mCode.back().mIndex, 0);
    }

    TEST(ObScriptFrontend, cacheIdentitySeparatesRepeatedPayloads)
    {
        ObScript::CompilationCache cache;
        ObScript::ScriptUnit first = makeUnit(0, "begin gamemode\nreturn\nend\n");
        first.mDefinition.globalReferences.push_back(ESM::FormKey::content("memory.esm", 0x42));
        const ObScript::ScriptUnit second = makeUnit(1, "begin gamemode\nreturn\nend\n");
        const ObScript::CompilationResult firstResult = cache.compile(first);
        EXPECT_FALSE(firstResult.mCacheHit);
        ASSERT_TRUE(firstResult.mProgram);
        EXPECT_EQ(firstResult.mProgram->mReferences, first.mDefinition.globalReferences);
        EXPECT_FALSE(cache.compile(second).mCacheHit);
        EXPECT_TRUE(cache.compile(first).mCacheHit);
        EXPECT_EQ(cache.size(), 2);
        ObScript::ScriptUnit changed = first;
        changed.mDefinition.globalReferences[0] = ESM::FormKey::content("memory.esm", 0x43);
        EXPECT_THROW(cache.compile(changed), std::runtime_error);
    }

    TEST(ObScriptFrontend, decodesOrdinaryAndReferenceQualifiedScda)
    {
        const std::vector<std::uint8_t> data{
            0x10, 0, 0, 0,
            0x1c, 0, 3, 0, 0x15, 0, 3, 0, 'r', 1, 0,
            0x11, 0, 0, 0,
        };
        const ObScript::BytecodeDecoder decoder;
        const std::vector<ObScript::DecodedBytecodeInstruction> decoded = decoder.decode(data);
        ASSERT_EQ(decoded.size(), 3);
        EXPECT_EQ(decoded[1].mCallingReference, 3);
        EXPECT_EQ(decoded[1].mOpcode, 0x15);
        EXPECT_EQ(decoder.decodeAtoms(decoded).mFormReferences, 2);
        std::vector<std::uint8_t> truncated = data;
        truncated.pop_back();
        EXPECT_THROW(decoder.decode(truncated), std::runtime_error);
    }

    TEST(ObScriptFrontend, boundedMalformedAndMutationCorporaFailStructurally)
    {
        const std::string original
            = "scn MutationProbe\nshort value\nbegin gamemode\nif GetDisabled == 0\nset value to 1\nendif\nend\n";
        for (std::size_t offset = 0; offset < original.size(); ++offset)
        {
            std::string mutated = original;
            mutated[offset] ^= static_cast<char>(0x5a);
            try
            {
                static_cast<void>(ObScript::Parser{}.parse(mutated));
            }
            catch (const ObScript::FrontendError& error)
            {
                EXPECT_FALSE(error.diagnostic().mCode.empty());
                EXPECT_GE(error.diagnostic().mLocation.mLine, 1);
            }
        }
        const std::string invalidByte(1, static_cast<char>(0xff));
        try
        {
            static_cast<void>(ObScript::Lexer{}.tokenize(invalidByte));
            FAIL() << "Invalid source byte was accepted";
        }
        catch (const ObScript::FrontendError& error)
        {
            EXPECT_EQ(error.diagnostic().mCode, "OBSL002");
        }

        const std::vector<std::uint8_t> bytecode{
            0x10, 0, 0, 0,
            0x1c, 0, 3, 0, 0x15, 0, 3, 0, 'r', 1, 0,
            0x11, 0, 0, 0,
        };
        const ObScript::BytecodeDecoder decoder;
        for (std::size_t size = 0; size <= bytecode.size(); ++size)
        {
            try
            {
                static_cast<void>(decoder.decode(std::span(bytecode).first(size)));
            }
            catch (const std::runtime_error& error)
            {
                EXPECT_FALSE(std::string_view(error.what()).empty());
            }
        }
    }

    TEST(ObScriptCorpus, retainsExactRepeatedInfoAndQuestPayloadsAsSeparateUnits)
    {
        const LoadedEmbeddedScripts loaded = readEmbeddedScripts();
        ASSERT_EQ(loaded.mInfo.mResultScripts.size(), 2);
        ASSERT_EQ(loaded.mQuest.mResultScripts.size(), 2);
        EXPECT_EQ(loaded.mInfo.mResultScripts[0].sourceData, loaded.mInfo.mResultScripts[1].sourceData);
        EXPECT_EQ(loaded.mInfo.mResultScripts[0].compiledData, loaded.mInfo.mResultScripts[1].compiledData);
        ASSERT_EQ(loaded.mInfo.mResultScripts[0].globalReferences.size(), 1);
        EXPECT_EQ(loaded.mInfo.mResultScripts[0].globalReferences[0], ESM::FormKey::content("memory.esm", 0x42));
        EXPECT_EQ(loaded.mQuest.mResultScripts[0].stage, 20);
        EXPECT_EQ(loaded.mQuest.mResultScripts[0].stageEntry, 0);
        EXPECT_EQ(loaded.mQuest.mResultScripts[1].stageEntry, 1);

        ObScript::Corpus corpus;
        corpus.add(loaded.mInfo, "memory.esm");
        corpus.add(loaded.mQuest, "memory.esm");
        corpus.finalize();
        ASSERT_EQ(corpus.units().size(), 4);
        EXPECT_EQ(corpus.sourceCount(), 4);
        EXPECT_EQ(corpus.compiledCount(), 4);
        for (std::size_t i = 1; i < corpus.units().size(); ++i)
            EXPECT_NE(corpus.units()[i - 1].mId.serialize(), corpus.units()[i].mId.serialize());
    }
}
