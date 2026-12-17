#include "scda.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

namespace ObScript
{
    namespace
    {
        // Serialized SCDA opcodes, independent of the execution VM's OpCode.
        namespace RecordOp
        {
            constexpr std::uint16_t BeginBlock = 0x10;
            constexpr std::uint16_t EndBlock = 0x11;
            constexpr std::uint16_t Set = 0x15;
            constexpr std::uint16_t If = 0x16;
            constexpr std::uint16_t Else = 0x17;
            constexpr std::uint16_t ElseIf = 0x18;
            constexpr std::uint16_t EndIf = 0x19;
            constexpr std::uint16_t CallingReference = 0x1c;
            constexpr std::uint16_t ScriptName = 0x1d;
            constexpr std::uint16_t Return = 0x1e;
        }

        std::uint16_t read16(std::span<const std::uint8_t> data, std::size_t offset)
        {
            if (offset + 2 > data.size())
                throw std::runtime_error("Truncated SCDA 16-bit field at offset " + std::to_string(offset));
            return static_cast<std::uint16_t>(data[offset] | (static_cast<std::uint16_t>(data[offset + 1]) << 8));
        }

        void countStatements(const std::vector<Statement>& statements, std::map<std::uint16_t, std::size_t>& result)
        {
            for (const Statement& statement : statements)
            {
                switch (statement.mKind)
                {
                    case StatementKind::Set:
                        ++result[RecordOp::Set];
                        break;
                    case StatementKind::If:
                        ++result[RecordOp::If];
                        ++result[RecordOp::EndIf];
                        for (std::size_t i = 1; i < statement.mClauses.size(); ++i)
                            ++result[statement.mClauses[i].mCondition ? RecordOp::ElseIf : RecordOp::Else];
                        for (const Clause& clause : statement.mClauses)
                            countStatements(clause.mBody, result);
                        break;
                    case StatementKind::Return:
                        ++result[RecordOp::Return];
                        break;
                    default:
                        break;
                }
            }
        }

        std::map<std::uint16_t, std::size_t> sourceStructure(const Script& source)
        {
            std::map<std::uint16_t, std::size_t> result;
            if (source.mName)
                ++result[RecordOp::ScriptName];
            result[RecordOp::BeginBlock] = source.mBlocks.size();
            result[RecordOp::EndBlock] = source.mBlocks.size();
            for (const EventBlock& block : source.mBlocks)
                countStatements(block.mBody, result);
            countStatements(source.mStray, result);
            return result;
        }
    }

    bool BytecodeComparison::structureMatches() const
    {
        for (const StructuralComparison& value : mStructure)
        {
            if (!value.matches())
                return false;
        }
        return true;
    }

    std::vector<DecodedBytecodeInstruction> BytecodeDecoder::decode(std::span<const std::uint8_t> data) const
    {
        std::vector<DecodedBytecodeInstruction> result;
        std::size_t offset = 0;
        const auto readWord = [&] {
            const auto word = read16(data, offset);
            offset += sizeof(word);
            return word;
        };
        while (offset < data.size())
        {
            const std::size_t instructionOffset = offset;
            const auto opcode = readWord();
            const auto operand = readWord();
            DecodedBytecodeInstruction instruction;
            instruction.mOffset = instructionOffset;
            instruction.mOpcode = opcode;
            std::size_t payloadSize = operand;
            if (opcode == RecordOp::CallingReference)
            {
                // A reference-qualified command uses the otherwise length-shaped
                // word as its SCRO table index, followed by a normal command
                // opcode and payload length.
                instruction.mCallingReference = operand;
                instruction.mOpcode = readWord();
                payloadSize = readWord();
            }
            if (payloadSize > data.size() - offset)
                throw std::runtime_error("SCDA instruction payload exceeds bytecode at offset "
                    + std::to_string(instructionOffset));
            instruction.mPayload.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                data.begin() + static_cast<std::ptrdiff_t>(offset + payloadSize));
            offset += payloadSize;
            result.push_back(std::move(instruction));
        }
        return result;
    }

    DecodedAtomCounts BytecodeDecoder::decodeAtoms(
        const std::vector<DecodedBytecodeInstruction>& instructions) const
    {
        // Encoded atoms include the marker byte.
        constexpr auto referenceSize = 1 + sizeof(std::uint16_t);
        constexpr auto integerSize = 1 + sizeof(std::int32_t);
        constexpr auto floatSize = 1 + sizeof(double);
        DecodedAtomCounts result;
        for (const DecodedBytecodeInstruction& instruction : instructions)
        {
            if (instruction.mCallingReference)
                ++result.mFormReferences;
            const std::vector<std::uint8_t>& data = instruction.mPayload;
            for (std::size_t i = 0; i < data.size();)
            {
                const std::uint8_t marker = data[i];
                if ((marker == 's' || marker == 'l' || marker == 'f') && data.size() - i >= referenceSize)
                {
                    ++result.mLocalReferences;
                    i += referenceSize;
                }
                else if ((marker == 'r' || marker == 'G') && data.size() - i >= referenceSize)
                {
                    ++result.mFormReferences;
                    i += referenceSize;
                }
                else if (marker == 'n' && data.size() - i >= integerSize)
                {
                    ++result.mIntegerLiterals;
                    i += integerSize;
                }
                else if (marker == 'z' && data.size() - i >= floatSize)
                {
                    ++result.mFloatLiterals;
                    i += floatSize;
                }
                else
                    ++i;
            }
        }
        return result;
    }

    BytecodeComparison BytecodeDecoder::compare(
        const Script& source, std::span<const std::uint8_t> data, std::optional<std::uint32_t> headerSize) const
    {
        BytecodeComparison result;
        result.mInstructions = decode(data);
        result.mDecoded = true;
        result.mHeaderSizeMatches = !headerSize || *headerSize == data.size();
        result.mAtoms = decodeAtoms(result.mInstructions);
        const std::map<std::uint16_t, std::size_t> expected = sourceStructure(source);
        std::map<std::uint16_t, std::size_t> actual;
        for (const DecodedBytecodeInstruction& instruction : result.mInstructions)
        {
            // Reference-qualified calls retain their nested opcode and do not
            // contribute the RecordOp::CallingReference wrapper to control-flow comparison.
            ++actual[instruction.mOpcode];
        }
        constexpr std::array opcodes{ RecordOp::ScriptName, RecordOp::BeginBlock, RecordOp::EndBlock,
            RecordOp::Set, RecordOp::If, RecordOp::Else, RecordOp::ElseIf, RecordOp::EndIf, RecordOp::Return };
        for (const std::uint16_t opcode : opcodes)
            result.mStructure.push_back({ opcode, expected.contains(opcode) ? expected.at(opcode) : 0,
                actual.contains(opcode) ? actual.at(opcode) : 0 });
        return result;
    }
}
