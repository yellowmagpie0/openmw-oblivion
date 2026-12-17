#include "tes4layout.hpp"
/*
  Copyright (C) 2020-2021 cc9cii

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  cc9cii cc9c@iinet.net.au

  Much of the information on the data structures are based on the information
  from Tes4Mod:Mod_File_Format and Tes5Mod:File_Formats but also refined by
  trial & error.  See http://en.uesp.net/wiki for details.

*/
#include "loadinfo.hpp"

#include <cstring>
#include <stdexcept>

#include <components/esm/refid.hpp>

#include "reader.hpp"
//#include "writer.hpp"

void ESM4::DialogInfo::load(ESM4::Reader& reader)
{
    mId = reader.getFormIdFromHeader();
    mFormKey = reader.getFormKeyFromHeader();
    mFlags = reader.hdr().record.flags;

    mEditorId = ESM::RefId(mId).serializeText(); // FIXME: quick workaround to use existing code

    ScriptDefinition currentScript;
    bool scriptStarted = false;
    const auto finishScript = [&]() {
        if (scriptStarted)
            mResultScripts.push_back(std::move(currentScript));
        currentScript = {};
        scriptStarted = false;
    };
    const auto startScript = [&]() { scriptStarted = true; };
    bool responseStarted = false;
    const auto finishResponse = [&]() {
        if (responseStarted)
            mResponses.push_back({ mResponseData, mResponse, mNotes, mEdits });
    };

    while (reader.getSubRecordHeader())
    {
        const ESM4::SubRecordHeader& subHdr = reader.subRecordHeader();
        switch (subHdr.typeId)
        {
            case ESM::fourCC("QSTI"):
                if (subHdr.dataSize != 4 || !reader.getFormId(mQuest, mQuestKey))
                    reader.fail("INFO QSTI must have four bytes");
                break; // FormId quest id
            case ESM::fourCC("SNDD"):
                reader.getFormId(mSound);
                break; // FO3 (not used in FONV?)
            case ESM::fourCC("TRDT"):
            {
                if (!reader.hasFormVersion() && subHdr.dataSize != 16)
                    reader.fail("TES4 INFO TRDT must have 16 bytes");
                finishResponse();
                responseStarted = true;
                mResponseData = {};
                mResponse.clear();
                mNotes.clear();
                mEdits.clear();
                if (subHdr.dataSize == 16) // TES4
                    reader.get(&mResponseData, 16);
                else if (subHdr.dataSize == 20) // FO3
                    reader.get(&mResponseData, 20);
                else // FO3/FONV
                {
                    reader.get(mResponseData);
                    if (mResponseData.sound)
                        reader.adjustFormId(mResponseData.sound);
                }

                break;
            }
            case ESM::fourCC("NAM1"):
                reader.getLocalizedString(mResponse);
                break; // response text
            case ESM::fourCC("NAM2"):
                reader.getZString(mNotes);
                break; // actor notes
            case ESM::fourCC("NAM3"):
                reader.getZString(mEdits);
                break; // not in TES4
            case ESM::fourCC("CTDA"): // FIXME: how to detect if 1st/2nd param is a formid?
            case ESM::fourCC("CTDT"):
            {
                if (subHdr.typeId == ESM::fourCC("CTDT") && subHdr.dataSize != Tes4Layout::Condition::LegacySize)
                    reader.fail("INFO CTDT must have 20 bytes");
                if (!reader.hasFormVersion() && subHdr.typeId == ESM::fourCC("CTDA")
                    && subHdr.dataSize != Tes4Layout::Condition::Size)
                    reader.fail("TES4 INFO CTDA must have 24 bytes");
                if (Tes4Layout::Condition::nativeSize(subHdr.dataSize))
                {
                    std::vector<std::uint8_t> data(subHdr.dataSize);
                    if (!reader.get(data.data(), data.size()))
                        reader.fail("INFO condition is truncated");
                    mTargetCondition = {};
                    std::memcpy(&mTargetCondition, data.data(), data.size());
                    reader.recordCurrentSubRecordFormIds(data);
                    mCanonicalConditions.push_back(decodePackageCondition(data,
                        [&reader](ESM::FormId raw) { return reader.resolveRawFormId(raw); }));
                }
                else if (subHdr.dataSize == 28)
                {
                    reader.get(mTargetCondition); // FO3/FONV
                    reader.recordCurrentSubRecordFormIds(mTargetCondition);
                    if (mTargetCondition.reference)
                        reader.adjustFormId(mTargetCondition.reference);
                }
                else // TES5
                {
                    reader.get(&mTargetCondition, 20);
                    if (subHdr.dataSize == 36)
                        reader.getFormId(mParam3);
                    reader.get(mTargetCondition.runOn);
                    reader.get(mTargetCondition.reference);
                    reader.recordCurrentSubRecordFormIds(mTargetCondition);
                    if (mTargetCondition.reference)
                        reader.adjustFormId(mTargetCondition.reference);
                    reader.skipSubRecordData(4); // unknown
                }

                break;
            }
            case ESM::fourCC("SCHR"):
            {
                if (scriptStarted)
                    finishScript();
                startScript();
                reader.get(currentScript.scriptHeader);
                currentScript.hasHeader = true;

                break;
            }
            case ESM::fourCC("SCDA"):
            {
                if (currentScript.compiledData.has_value())
                    finishScript();
                startScript();
                std::vector<std::uint8_t> data(subHdr.dataSize);
                if (!data.empty() && !reader.get(data.data(), data.size()))
                    throw std::runtime_error("ESM4::INFO::load - Truncated SCDA payload");
                currentScript.compiledData = std::move(data);
                break;
            }
            case ESM::fourCC("SCTX"):
            {
                if (currentScript.sourceData.has_value())
                    finishScript();
                startScript();
                std::vector<std::uint8_t> raw;
                if (!reader.getRawString(raw, currentScript.scriptSource))
                    throw std::runtime_error("ESM4::INFO::load - Truncated SCTX payload");
                currentScript.sourceData = std::move(raw);
                break;
            }
            case ESM::fourCC("SCRO"):
            {
                startScript();
                ESM::FormKey key;
                reader.getFormKey(key);
                currentScript.globalReferences.push_back(std::move(key));
                break;
            }
            case ESM::fourCC("SLSD"):
            {
                startScript();
                ScriptLocalVariableData localVar{};
                reader.get(localVar.index);
                reader.get(localVar.unknown1);
                reader.get(localVar.unknown2);
                reader.get(localVar.unknown3);
                reader.get(localVar.type);
                reader.get(localVar.unknown4);
                currentScript.localVarData.push_back(std::move(localVar));
                // WARN: assumes SCVR will follow immediately

                break;
            }
            case ESM::fourCC("SCVR"): // assumed always pair with SLSD
            {
                if (!currentScript.localVarData.empty())
                    reader.getZString(currentScript.localVarData.back().variableName);
                else
                    reader.skipSubRecordData();

                break;
            }
            case ESM::fourCC("SCRV"):
            {
                std::uint32_t index = 0;
                reader.get(index);

                startScript();
                currentScript.localRefVarIndex.push_back(index);

                break;
            }
            case ESM::fourCC("NEXT"): // FO3/FONV marker for next script header
            {
                finishScript();

                break;
            }
            case ESM::fourCC("DATA"): // always 3 for TES4 ?
            {
                if (!reader.hasFormVersion() && subHdr.dataSize != 2 && subHdr.dataSize != 3)
                    reader.fail("TES4 INFO DATA must have 2 or 3 bytes");
                if (subHdr.dataSize == 2 || subHdr.dataSize == 3) // TES4, legacy records omit flags
                {
                    reader.get(mDialType);
                    reader.get(mNextSpeaker);
                    std::uint8_t flags = 0;
                    if (subHdr.dataSize == 3)
                        reader.get(flags);
                    mInfoFlags = flags;
                }
                else if (subHdr.dataSize == 4) // FO3/FONV
                {
                    reader.get(mDialType);
                    reader.get(mNextSpeaker);
                    reader.get(mInfoFlags);
                }
                else
                    reader.skipSubRecordData(); // FIXME
                break;
            }
            case ESM::fourCC("PNAM"):
            {
                ESM::FormKey previous;
                if (subHdr.dataSize != 4 || !reader.getFormId(mPreviousInfo, previous))
                    reader.fail("INFO PNAM must have four bytes");
                mPreviousInfoKey = std::move(previous);
                break;
            }
            case ESM::fourCC("NAME"): // FormId add topic (not always present)
            case ESM::fourCC("TCLT"): // FormId choice
            case ESM::fourCC("TCLF"): // FormId
            {
                if (reader.hasFormVersion())
                {
                    reader.skipSubRecordData();
                    break;
                }
                ESM::FormId id;
                ESM::FormKey key;
                if (subHdr.dataSize != 4 || !reader.getFormId(id, key))
                    reader.fail("INFO topic link must have four bytes");
                auto& links = subHdr.typeId == ESM::fourCC("TCLT") ? mChoiceTopics
                    : subHdr.typeId == ESM::fourCC("TCLF") ? mLinkFromTopics : mAddedTopics;
                links.push_back(std::move(key));
                break;
            }
            case ESM::fourCC("SCHD"): // 28 bytes
            case ESM::fourCC("TPIC"): // TES4 DLC
            case ESM::fourCC("ANAM"): // FO3 speaker formid
            case ESM::fourCC("DNAM"): // FO3 speech challenge
            case ESM::fourCC("KNAM"): // FO3 formid
            case ESM::fourCC("LNAM"): // FONV
            case ESM::fourCC("TCFU"): // FONV
            case ESM::fourCC("TIFC"): // TES5
            case ESM::fourCC("TWAT"): // TES5
            case ESM::fourCC("CIS1"): // TES5
            case ESM::fourCC("CIS2"): // TES5
            case ESM::fourCC("CNAM"): // TES5
            case ESM::fourCC("ENAM"): // TES5
            case ESM::fourCC("EDID"): // TES5
            case ESM::fourCC("VMAD"): // TES5
            case ESM::fourCC("BNAM"): // TES5
            case ESM::fourCC("SNAM"): // TES5
            case ESM::fourCC("ONAM"): // TES5
            case ESM::fourCC("QNAM"): // TES5 for mScript
            case ESM::fourCC("RNAM"): // TES5
            case ESM::fourCC("ALFA"): // FO4
            case ESM::fourCC("GNAM"): // FO4
            case ESM::fourCC("GREE"): // FO4
            case ESM::fourCC("INAM"): // FO4
            case ESM::fourCC("INCC"): // FO4
            case ESM::fourCC("INTV"): // FO4
            case ESM::fourCC("IOVR"): // FO4
            case ESM::fourCC("MODQ"): // FO4
            case ESM::fourCC("NAM0"): // FO4
            case ESM::fourCC("NAM4"): // FO4
            case ESM::fourCC("NAM9"): // FO4
            case ESM::fourCC("SRAF"): // FO4
            case ESM::fourCC("TIQS"): // FO4
            case ESM::fourCC("TNAM"): // FO4
            case ESM::fourCC("TRDA"): // FO4
            case ESM::fourCC("TSCE"): // FO4
            case ESM::fourCC("WZMD"): // FO4
                reader.skipSubRecordData();
                break;
            default:
                throw std::runtime_error("ESM4::INFO::load - Unknown subrecord " + ESM::printName(subHdr.typeId));
        }
    }
    finishResponse();
    finishScript();
}

// void ESM4::DialogInfo::save(ESM4::Writer& writer) const
//{
// }

// void ESM4::DialogInfo::blank()
//{
// }
