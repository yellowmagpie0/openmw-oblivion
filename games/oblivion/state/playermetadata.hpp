#pragma once

#include <games/oblivion/state/saveversion.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm3/loadclas.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include "runtimestate.hpp"

namespace MWWorld
{
    inline ESM::NPC prepareRestoredPlayerMetadata(const ESMStore& store, const ESM4::RuntimeState& state,
        const ESMStore& incoming, const std::vector<std::string>& contentFiles)
    {
        const auto* source = store.searchForRestore<ESM::NPC>(ESM::RefId::stringRefId("Player"), incoming);
        if (!source)
            throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
        auto player = *source;
        if (state.mVersion < ESM4::SaveVersion::PlayerMetadata)
            return player;
        const ESM::FormKeyResolver resolver(contentFiles);
        const auto race = resolver.toFormId(state.mPlayer.mRace);
        const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
        if (!characterClass && !state.mPlayer.mClass.isDynamic())
            throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
        const auto classId = characterClass ? ESM::RefId(*characterClass) : source->mClass;
        if (!race || !store.get<ESM::Race>().searchStatic(ESM::RefId(*race))
            || !store.searchForRestore<ESM::Class>(classId, incoming))
            throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
        player.mName = state.mPlayer.mName;
        player.mRace = ESM::RefId(*race);
        player.mClass = classId;
        player.setIsMale(!state.mPlayer.mFemale);
        return player;
    }
}
